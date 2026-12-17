#include "nexus/runtime/tokenizer.h"

#include "tokenizer_internal.hpp"
#include "nexus/runtime/error.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace nexus::runtime {
namespace {

// ---------------------------------------------------------------------------
// UTF-8 helpers

bool is_utf8_continuation(std::uint8_t byte) noexcept
{
    return (byte & 0xC0U) == 0x80U;
}

void append_utf8(std::uint32_t codepoint, std::string& out)
{
    if (codepoint <= 0x7FU) {
        out.push_back(static_cast<char>(codepoint));
    } else if (codepoint <= 0x7FFU) {
        out.push_back(static_cast<char>(0xC0U | (codepoint >> 6U)));
        out.push_back(static_cast<char>(0x80U | (codepoint & 0x3FU)));
    } else if (codepoint <= 0xFFFFU) {
        out.push_back(static_cast<char>(0xE0U | (codepoint >> 12U)));
        out.push_back(static_cast<char>(0x80U | ((codepoint >> 6U) & 0x3FU)));
        out.push_back(static_cast<char>(0x80U | (codepoint & 0x3FU)));
    } else {
        out.push_back(static_cast<char>(0xF0U | (codepoint >> 18U)));
        out.push_back(static_cast<char>(0x80U | ((codepoint >> 12U) & 0x3FU)));
        out.push_back(static_cast<char>(0x80U | ((codepoint >> 6U) & 0x3FU)));
        out.push_back(static_cast<char>(0x80U | (codepoint & 0x3FU)));
    }
}

struct Codepoint {
    std::uint32_t value = 0;
    std::size_t offset = 0;
    std::size_t length = 0;
};

void decode_utf8(std::string_view text, std::vector<Codepoint>& out)
{
    std::size_t i = 0;
    while (i < text.size()) {
        const auto lead = static_cast<std::uint8_t>(text[i]);
        std::size_t length = 0;
        std::uint32_t value = 0;
        if (lead <= 0x7FU) {
            length = 1;
            value = lead;
        } else if (lead >= 0xC2U && lead <= 0xDFU) {
            length = 2;
            value = lead & 0x1FU;
        } else if (lead >= 0xE0U && lead <= 0xEFU) {
            length = 3;
            value = lead & 0x0FU;
        } else if (lead >= 0xF0U && lead <= 0xF4U) {
            length = 4;
            value = lead & 0x07U;
        } else {
            fail(ErrorCode::invalid_argument,
                 "input is not valid UTF-8 (invalid leading byte)");
        }
        if (i + length > text.size()) {
            fail(ErrorCode::invalid_argument, "input ends inside a UTF-8 sequence");
        }
        for (std::size_t j = 1; j < length; ++j) {
            const auto byte = static_cast<std::uint8_t>(text[i + j]);
            if (!is_utf8_continuation(byte)) {
                fail(ErrorCode::invalid_argument,
                     "input is not valid UTF-8 (bad continuation byte)");
            }
            value = (value << 6U) | (byte & 0x3FU);
        }
        if (length == 3) {
            const auto second = static_cast<std::uint8_t>(text[i + 1]);
            if (lead == 0xE0U && second < 0xA0U) {
                fail(ErrorCode::invalid_argument, "overlong UTF-8 sequence rejected");
            }
            if (lead == 0xEDU && second > 0x9FU) {
                fail(ErrorCode::invalid_argument, "UTF-8 surrogate rejected");
            }
        } else if (length == 4) {
            const auto second = static_cast<std::uint8_t>(text[i + 1]);
            if (lead == 0xF0U && second < 0x90U) {
                fail(ErrorCode::invalid_argument, "overlong UTF-8 sequence rejected");
            }
            if (lead == 0xF4U && second > 0x8FU) {
                fail(ErrorCode::invalid_argument,
                     "UTF-8 code point above U+10FFFF");
            }
        }
        out.push_back(Codepoint{value, i, length});
        i += length;
    }
}

// ---------------------------------------------------------------------------
// Unicode classification for the Qwen2 pre-tokenizer

bool is_newline(std::uint32_t cp) noexcept
{
    return cp == 0x0AU || cp == 0x0DU || cp == 0x2028U || cp == 0x2029U;
}

bool is_space(std::uint32_t cp) noexcept
{
    if (cp == 0x09U || cp == 0x0AU || cp == 0x0BU || cp == 0x0CU ||
        cp == 0x0DU || cp == 0x20U || cp == 0xA0U || cp == 0x1680U ||
        cp == 0x2028U || cp == 0x2029U || cp == 0x202FU || cp == 0x205FU ||
        cp == 0x3000U) {
        return true;
    }
    return cp >= 0x2000U && cp <= 0x200AU;
}

struct Range {
    std::uint32_t first;
    std::uint32_t last;
};

bool in_ranges(std::uint32_t cp, const Range* ranges, std::size_t count) noexcept
{
    for (std::size_t i = 0; i < count; ++i) {
        if (cp >= ranges[i].first && cp <= ranges[i].last) {
            return true;
        }
    }
    return false;
}

bool is_number(std::uint32_t cp) noexcept
{
    static constexpr Range kNumberRanges[] = {
        {0x0030, 0x0039}, {0x0660, 0x0669}, {0x06F0, 0x06F9},
        {0x07C0, 0x07C9}, {0x0966, 0x096F}, {0x09E6, 0x09EF},
        {0x0A66, 0x0A6F}, {0x0AE6, 0x0AEF}, {0x0B66, 0x0B6F},
        {0x0BE6, 0x0BEF}, {0x0C66, 0x0C6F}, {0x0CE6, 0x0CEF},
        {0x0D66, 0x0D6F}, {0x0DE6, 0x0DEF}, {0x0E50, 0x0E59},
        {0x0ED0, 0x0ED9}, {0x0F20, 0x0F29}, {0x1040, 0x1049},
        {0x1090, 0x1099}, {0x17E0, 0x17E9}, {0x1810, 0x1819},
        {0x1946, 0x194F}, {0x19D0, 0x19D9}, {0x1A80, 0x1A89},
        {0x1A90, 0x1A99}, {0x1B50, 0x1B59}, {0x1BB0, 0x1BB9},
        {0x1C40, 0x1C49}, {0x1C50, 0x1C59}, {0xFF10, 0xFF19},
    };
    return in_ranges(cp, kNumberRanges,
                     sizeof(kNumberRanges) / sizeof(kNumberRanges[0]));
}

bool is_letter(std::uint32_t cp) noexcept
{
    if (cp < 0x80U) {
        return (cp >= 0x41U && cp <= 0x5AU) || (cp >= 0x61U && cp <= 0x7AU) ||
               cp == 0xAAU || cp == 0xB5U || cp == 0xBAU;
    }
    if (is_space(cp) || is_newline(cp) || is_number(cp)) {
        return false;
    }
    if (cp == 0xA0U) {
        return false;
    }
    if ((cp >= 0x2000U && cp <= 0x206FU) ||
        (cp >= 0x2070U && cp <= 0x20CFU) ||
        (cp >= 0x20D0U && cp <= 0x20FFU) ||
        (cp >= 0x2100U && cp <= 0x214FU) ||
        (cp >= 0x2190U && cp <= 0x2BFFU) ||
        (cp >= 0x2E00U && cp <= 0x2E7FU) ||
        (cp >= 0x3000U && cp <= 0x303FU) ||
        (cp >= 0xFE00U && cp <= 0xFE0FU) ||
        (cp >= 0xFE30U && cp <= 0xFE4FU) ||
        (cp >= 0xFE50U && cp <= 0xFE6FU) ||
        (cp >= 0xFF00U && cp <= 0xFF0FU) ||
        (cp >= 0xFF1AU && cp <= 0xFF20U) ||
        (cp >= 0xFF3BU && cp <= 0xFF40U) ||
        (cp >= 0xFF5BU && cp <= 0xFF65U) ||
        (cp >= 0xFFE0U && cp <= 0xFFEEU) ||
        (cp >= 0x1F000U && cp <= 0x1FAFFU) ||
        (cp >= 0x2600U && cp <= 0x27BFU) ||
        (cp >= 0xD800U && cp <= 0xDFFFU) ||
        (cp >= 0xE000U && cp <= 0xF8FFU)) {
        return false;
    }
    return true;
}

bool is_other(std::uint32_t cp) noexcept
{
    return !is_space(cp) && !is_newline(cp) && !is_letter(cp) && !is_number(cp);
}

// The Qwen2 / GPT-4 style pre-tokenizer:
// (?i:'s|'t|'re|'ve|'m|'ll|'d)|[^\r\n\p{L}\p{N}]?\p{L}+|\p{N}|
//  ?[^\s\p{L}\p{N}]+[\r\n]*|\s*[\r\n]+|\s+(?!\S)|\s+
// The Llama 3 ('llama-bpe') variant is identical except that numbers
// group up to three digits (\p{N}{1,3}) instead of one.
void pre_tokenize_qwen2(std::string_view text, std::vector<std::string_view>& out,
                        std::size_t number_run_max = 1)
{
    std::vector<Codepoint> cps;
    decode_utf8(text, cps);
    const std::size_t n = cps.size();
    std::size_t i = 0;
    const auto emit = [&](std::size_t begin, std::size_t end) {
        const std::size_t byte_begin = cps[begin].offset;
        const std::size_t byte_end =
            end < n ? cps[end].offset : text.size();
        out.push_back(text.substr(byte_begin, byte_end - byte_begin));
    };
    const auto is_contraction = [&](std::size_t index, std::size_t& length) {
        const std::size_t offset = cps[index].offset;
        if (offset + 1 >= text.size() || text[offset] != '\'') {
            return false;
        }
        const char c1 = static_cast<char>(
            std::tolower(static_cast<unsigned char>(text[offset + 1])));
        if (c1 == 's' || c1 == 't' || c1 == 'm' || c1 == 'd') {
            length = 2;
            return true;
        }
        if (offset + 2 < text.size()) {
            const char c2 = static_cast<char>(
                std::tolower(static_cast<unsigned char>(text[offset + 2])));
            if ((c1 == 'r' && c2 == 'e') || (c1 == 'v' && c2 == 'e') ||
                (c1 == 'l' && c2 == 'l')) {
                length = 3;
                return true;
            }
        }
        return false;
    };

    while (i < n) {
        std::size_t contraction_length = 0;
        if (cps[i].value == 0x27U && is_contraction(i, contraction_length)) {
            std::size_t end = i;
            while (end < n && cps[end].offset < cps[i].offset + contraction_length) {
                ++end;
            }
            emit(i, end);
            i = end;
            continue;
        }

        // [^\r\n\p{L}\p{N}]?\p{L}+
        {
            std::size_t j = i;
            if (!is_newline(cps[j].value) && !is_letter(cps[j].value) &&
                !is_number(cps[j].value)) {
                if (j + 1 < n && is_letter(cps[j + 1].value)) {
                    ++j;
                }
            }
            if (j < n && is_letter(cps[j].value)) {
                ++j;
                while (j < n && is_letter(cps[j].value)) {
                    ++j;
                }
                emit(i, j);
                i = j;
                continue;
            }
        }

        // \p{N} (qwen2) or \p{N}{1,3} (llama-bpe)
        if (is_number(cps[i].value)) {
            std::size_t j = i + 1;
            while (j < n && j - i < number_run_max &&
                   is_number(cps[j].value)) {
                ++j;
            }
            emit(i, j);
            i = j;
            continue;
        }

        //  ?[^\s\p{L}\p{N}]+[\r\n]*
        {
            std::size_t j = i;
            if (cps[j].value == 0x20U) {
                ++j;
            }
            if (j < n && is_other(cps[j].value)) {
                ++j;
                while (j < n && is_other(cps[j].value)) {
                    ++j;
                }
                while (j < n && is_newline(cps[j].value)) {
                    ++j;
                }
                emit(i, j);
                i = j;
                continue;
            }
        }

        // \s*[\r\n]+ : a maximal whitespace run that contains a newline.
        if (is_space(cps[i].value)) {
            std::size_t j = i;
            bool has_newline = false;
            while (j < n && is_space(cps[j].value)) {
                has_newline = has_newline || is_newline(cps[j].value);
                ++j;
            }
            if (has_newline) {
                emit(i, j);
                i = j;
                continue;
            }
            // \s+(?!\S): leave the last whitespace for the following token.
            if (j == n) {
                emit(i, j);
                i = j;
                continue;
            }
            if (j - i >= 2) {
                emit(i, j - 1);
                i = j - 1;
                continue;
            }
            // \s+
            emit(i, j);
            i = j;
            continue;
        }

        // The regex covers every code point; keep a safe fallback.
        emit(i, i + 1);
        i += 1;
    }
}

// ---------------------------------------------------------------------------
// GPT-2 byte-level BPE

const std::array<std::string, 256>& byte_to_unicode()
{
    static const std::array<std::string, 256> table = [] {
        std::array<std::string, 256> result;
        std::vector<bool> used(256, false);
        std::vector<std::uint32_t> codepoints(256, 0);
        for (int byte = 0x21; byte <= 0x7E; ++byte) {
            used[static_cast<std::size_t>(byte)] = true;
            codepoints[static_cast<std::size_t>(byte)] =
                static_cast<std::uint32_t>(byte);
        }
        for (int byte = 0xA1; byte <= 0xAC; ++byte) {
            used[static_cast<std::size_t>(byte)] = true;
            codepoints[static_cast<std::size_t>(byte)] =
                static_cast<std::uint32_t>(byte);
        }
        for (int byte = 0xAE; byte <= 0xFF; ++byte) {
            used[static_cast<std::size_t>(byte)] = true;
            codepoints[static_cast<std::size_t>(byte)] =
                static_cast<std::uint32_t>(byte);
        }
        std::uint32_t extra = 0;
        for (int byte = 0; byte < 256; ++byte) {
            if (!used[static_cast<std::size_t>(byte)]) {
                codepoints[static_cast<std::size_t>(byte)] = 256U + extra;
                extra += 1;
            }
        }
        for (int byte = 0; byte < 256; ++byte) {
            append_utf8(codepoints[static_cast<std::size_t>(byte)],
                        result[static_cast<std::size_t>(byte)]);
        }
        return result;
    }();
    return table;
}

std::string merge_key(std::string_view left, std::string_view right)
{
    std::string key;
    key.reserve(left.size() + right.size() + 1);
    key.append(left);
    key.push_back('\0');
    key.append(right);
    return key;
}

class Gpt2BpeTokenizer final : public Tokenizer {
public:
    explicit Gpt2BpeTokenizer(TokenizerSpec spec)
        : spec_(std::move(spec))
    {
        validate_and_index();
    }

    TokenizerKind kind() const noexcept override { return TokenizerKind::gpt2_bpe; }

    std::string_view name() const noexcept override { return "gpt2-byte-bpe"; }

    std::vector<std::int32_t> encode(std::string_view text,
                                     const EncodeOptions& options) const override
    {
        std::vector<std::int32_t> output;
        if (options.parse_special_tokens) {
            std::size_t position = 0;
            while (position < text.size()) {
                const auto match = find_special(text, position);
                if (match.has_value()) {
                    output.push_back(match->second);
                    position += match->first;
                    continue;
                }
                std::size_t next = text.size();
                for (const auto& special : special_tokens_) {
                    const auto found = text.find(special.first, position + 1);
                    if (found != std::string_view::npos) {
                        next = std::min(next, found);
                    }
                }
                encode_plain(text.substr(position, next - position), output);
                position = next;
            }
        } else {
            encode_plain(text, output);
        }

        if (options.add_bos) {
            if (spec_.bos_token_id < 0) {
                fail(ErrorCode::invalid_argument,
                     "add_bos requested but tokenizer has no BOS token");
            }
            output.insert(output.begin(), spec_.bos_token_id);
        }
        return output;
    }

    std::string decode(std::span<const std::int32_t> tokens,
                       const DecodeOptions& options) const override
    {
        std::string result;
        for (const auto token : tokens) {
            check_token(token);
            const auto index = static_cast<std::size_t>(token);
            const auto type = static_cast<TokenType>(spec_.token_types[index]);
            if (options.skip_special_tokens &&
                (type == TokenType::control || type == TokenType::user_defined)) {
                continue;
            }
            result.append(token_to_piece(token));
        }
        // Byte-level BPE encodes spaces as ordinary tokens, so a leading space
        // is meaningful text and is not stripped here.
        return result;
    }

    std::string token_to_piece(std::int32_t token) const override
    {
        check_token(token);
        const auto index = static_cast<std::size_t>(token);
        const auto type = static_cast<TokenType>(spec_.token_types[index]);
        if (type == TokenType::control || type == TokenType::user_defined ||
            type == TokenType::unknown || type == TokenType::unused) {
            return spec_.tokens[index];
        }
        return decode_bytes(spec_.tokens[index]);
    }

    std::string_view raw_token_text(std::int32_t token) const override
    {
        check_token(token);
        return spec_.tokens[static_cast<std::size_t>(token)];
    }

    TokenType token_type(std::int32_t token) const override
    {
        check_token(token);
        return static_cast<TokenType>(
            spec_.token_types[static_cast<std::size_t>(token)]);
    }

    bool is_special(std::int32_t token) const noexcept override
    {
        if (token < 0 || static_cast<std::size_t>(token) >= spec_.token_types.size()) {
            return false;
        }
        const auto type = static_cast<TokenType>(
            spec_.token_types[static_cast<std::size_t>(token)]);
        return type == TokenType::control || type == TokenType::user_defined;
    }

    bool is_byte(std::int32_t token) const noexcept override
    {
        return token >= 0 && static_cast<std::size_t>(token) < spec_.token_types.size() &&
               static_cast<TokenType>(spec_.token_types[static_cast<std::size_t>(token)]) ==
                   TokenType::byte;
    }

    std::int32_t bos_token_id() const noexcept override { return spec_.bos_token_id; }
    std::int32_t eos_token_id() const noexcept override { return spec_.eos_token_id; }
    std::int32_t unknown_token_id() const noexcept override
    {
        return spec_.unknown_token_id;
    }
    std::int32_t padding_token_id() const noexcept override
    {
        return spec_.padding_token_id;
    }

    std::size_t vocabulary_size() const noexcept override { return spec_.tokens.size(); }

    std::optional<bool> metadata_add_bos() const noexcept override
    {
        return spec_.add_bos;
    }

    std::optional<bool> metadata_add_eos() const noexcept override
    {
        return spec_.add_eos;
    }

    const TokenizerSpec& spec() const noexcept override { return spec_; }

private:
    std::optional<std::pair<std::size_t, std::int32_t>> find_special(
        std::string_view text, std::size_t position) const
    {
        for (const auto& special : special_tokens_) {
            if (text.compare(position, special.first.size(), special.first) == 0) {
                return std::make_pair(special.first.size(), special.second);
            }
        }
        return std::nullopt;
    }

    void check_token(std::int32_t token) const
    {
        if (token < 0 || static_cast<std::size_t>(token) >= spec_.tokens.size()) {
            fail(ErrorCode::out_of_range,
                 "token id " + std::to_string(token) + " is outside vocabulary [0, " +
                     std::to_string(spec_.tokens.size()) + ")");
        }
    }

    std::string decode_bytes(std::string_view encoded) const
    {
        std::vector<Codepoint> cps;
        decode_utf8(encoded, cps);
        std::string result;
        result.reserve(cps.size());
        for (const auto& cp : cps) {
            const auto bytes = encoded.substr(cp.offset, cp.length);
            const auto it = encoded_char_to_byte_.find(std::string(bytes));
            if (it == encoded_char_to_byte_.end()) {
                result.append(bytes);
            } else {
                result.push_back(static_cast<char>(it->second));
            }
        }
        return result;
    }

    void encode_plain(std::string_view text, std::vector<std::int32_t>& output) const
    {
        if (text.empty()) {
            return;
        }
        std::vector<std::string_view> pieces;
        pre_tokenize_qwen2(text, pieces,
                           spec_.pre == "llama-bpe" ? 3U : 1U);
        for (const auto piece : pieces) {
            std::vector<std::string> symbols;
            symbols.reserve(piece.size());
            for (const unsigned char byte : piece) {
                symbols.push_back(byte_to_unicode()[byte]);
            }
            apply_bpe(symbols);
            for (const auto& symbol : symbols) {
                const auto it = token_ids_.find(symbol);
                if (it != token_ids_.end()) {
                    output.push_back(it->second);
                    continue;
                }
                bool all_covered = true;
                std::vector<std::int32_t> fallback;
                std::vector<Codepoint> cps;
                decode_utf8(symbol, cps);
                for (const auto& cp : cps) {
                    const auto encoded =
                        symbol.substr(cp.offset, cp.length);
                    const auto char_it = token_ids_.find(std::string(encoded));
                    if (char_it == token_ids_.end()) {
                        all_covered = false;
                        break;
                    }
                    fallback.push_back(char_it->second);
                }
                if (all_covered) {
                    output.insert(output.end(), fallback.begin(), fallback.end());
                    continue;
                }
                if (spec_.unknown_token_id >= 0) {
                    output.push_back(spec_.unknown_token_id);
                    continue;
                }
                fail(ErrorCode::invalid_argument,
                     "text contains a symbol not representable by this vocabulary "
                     "and no unknown token is available");
            }
        }
    }

    void apply_bpe(std::vector<std::string>& symbols) const
    {
        if (symbols.size() < 2) {
            return;
        }
        for (;;) {
            bool found = false;
            std::size_t best_rank = std::numeric_limits<std::size_t>::max();
            std::size_t best_index = 0;
            for (std::size_t i = 0; i + 1 < symbols.size(); ++i) {
                const auto it =
                    merge_ranks_.find(merge_key(symbols[i], symbols[i + 1]));
                if (it != merge_ranks_.end() && it->second < best_rank) {
                    best_rank = it->second;
                    best_index = i;
                    found = true;
                }
            }
            if (!found) {
                break;
            }
            const std::string left = symbols[best_index];
            const std::string right = symbols[best_index + 1];
            std::vector<std::string> merged;
            merged.reserve(symbols.size());
            std::size_t i = 0;
            while (i < symbols.size()) {
                if (i + 1 < symbols.size() && symbols[i] == left &&
                    symbols[i + 1] == right) {
                    merged.push_back(left + right);
                    i += 2;
                } else {
                    merged.push_back(std::move(symbols[i]));
                    i += 1;
                }
            }
            symbols = std::move(merged);
        }
    }

    void validate_and_index()
    {
        if (spec_.model != "gpt2") {
            fail(ErrorCode::unsupported_tokenizer,
                 "GPT-2 tokenizer factory received model '" + spec_.model + "'");
        }
        // 'deepseek-r1-qwen' (DeepSeek-R1-Distill-Qwen) uses the same
        // byte-level pre-tokenizer pattern as 'qwen2'; only the declared
        // name differs. 'llama-bpe' (Llama 3 family) differs only in
        // grouping numbers up to three digits.
        if (spec_.pre != "qwen2" && spec_.pre != "deepseek-r1-qwen" &&
            spec_.pre != "llama-bpe") {
            fail(ErrorCode::unsupported_tokenizer,
                 "tokenizer.ggml.pre '" + spec_.pre +
                     "' is not supported (only the 'qwen2' / "
                     "'deepseek-r1-qwen' / 'llama-bpe' byte-level "
                     "pre-tokenizers are implemented)");
        }
        if (spec_.tokens.empty()) {
            fail(ErrorCode::unsupported_tokenizer, "tokenizer vocabulary is empty");
        }
        if (spec_.merges.empty()) {
            fail(ErrorCode::unsupported_tokenizer,
                 "GPT-2 byte-level BPE requires tokenizer.ggml.merges");
        }
        if (spec_.token_types.size() != spec_.tokens.size()) {
            fail(ErrorCode::unsupported_tokenizer,
                 "tokenizer token_type count does not match vocabulary size");
        }
        if (spec_.tokens.size() >
            static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max())) {
            fail(ErrorCode::unsupported_tokenizer, "vocabulary is too large");
        }

        const auto& b2u = byte_to_unicode();
        encoded_char_to_byte_.reserve(256);
        for (std::size_t byte = 0; byte < 256; ++byte) {
            encoded_char_to_byte_.emplace(b2u[byte], static_cast<std::uint8_t>(byte));
        }

        merge_ranks_.reserve(spec_.merges.size());
        for (std::size_t rank = 0; rank < spec_.merges.size(); ++rank) {
            const auto& merge = spec_.merges[rank];
            if (merge.find('\0') != std::string::npos) {
                fail(ErrorCode::unsupported_tokenizer,
                     "BPE merge rule contains an embedded NUL at index " +
                         std::to_string(rank));
            }
            const auto separator = merge.find(' ');
            if (separator == std::string::npos || separator == 0 ||
                separator + 1 >= merge.size()) {
                fail(ErrorCode::unsupported_tokenizer,
                     "malformed BPE merge rule at index " + std::to_string(rank));
            }
            const std::string_view left(merge.data(), separator);
            const std::string_view right(merge.data() + separator + 1,
                                         merge.size() - separator - 1);
            merge_ranks_.emplace(merge_key(left, right), rank);
        }

        token_ids_.reserve(spec_.tokens.size());
        special_tokens_.clear();
        for (std::size_t i = 0; i < spec_.tokens.size(); ++i) {
            const auto token = static_cast<std::int32_t>(i);
            const auto& text = spec_.tokens[i];
            if (text.empty()) {
                fail(ErrorCode::unsupported_tokenizer,
                     "tokenizer contains an empty token at id " + std::to_string(i));
            }
            const int raw_type = spec_.token_types[i];
            if (raw_type < 0 || raw_type > static_cast<int>(TokenType::byte)) {
                fail(ErrorCode::unsupported_tokenizer,
                     "tokenizer has an unknown token_type at id " +
                         std::to_string(i));
            }
            const auto type = static_cast<TokenType>(raw_type);
            switch (type) {
            case TokenType::normal:
                token_ids_.emplace(text, token);
                break;
            case TokenType::control:
            case TokenType::user_defined:
                special_tokens_.emplace_back(text, token);
                break;
            case TokenType::unknown:
            case TokenType::unused:
            case TokenType::byte:
                break;
            case TokenType::undefined:
                fail(ErrorCode::unsupported_tokenizer,
                     "token id " + std::to_string(i) +
                         " has undefined token_type");
            }
        }

        std::sort(special_tokens_.begin(), special_tokens_.end(),
                  [](const auto& left, const auto& right) {
                      if (left.first.size() != right.first.size()) {
                          return left.first.size() > right.first.size();
                      }
                      return left.second < right.second;
                  });

        const auto check_special_id = [this](std::int32_t id, const char* role) {
            if (id < 0) {
                return;
            }
            if (static_cast<std::size_t>(id) >= spec_.tokens.size()) {
                fail(ErrorCode::unsupported_tokenizer,
                     std::string(role) + " token id " + std::to_string(id) +
                         " is outside the vocabulary");
            }
        };
        check_special_id(spec_.bos_token_id, "BOS");
        check_special_id(spec_.eos_token_id, "EOS");
        check_special_id(spec_.unknown_token_id, "UNK");
        check_special_id(spec_.padding_token_id, "PAD");
    }

    TokenizerSpec spec_;
    std::unordered_map<std::string, std::int32_t> token_ids_;
    std::unordered_map<std::string, std::uint8_t> encoded_char_to_byte_;
    std::unordered_map<std::string, std::size_t> merge_ranks_;
    std::vector<std::pair<std::string, std::int32_t>> special_tokens_;
};

} // namespace

std::unique_ptr<Tokenizer> make_gpt2_tokenizer(TokenizerSpec spec)
{
    return std::make_unique<Gpt2BpeTokenizer>(std::move(spec));
}

} // namespace nexus::runtime
