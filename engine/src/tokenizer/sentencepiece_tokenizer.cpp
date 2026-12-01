#include "nexus/runtime/tokenizer.h"

#include "nexus/runtime/error.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace nexus::runtime {
namespace {

constexpr std::string_view kSentencePieceSpace = "\xE2\x96\x81"; // U+2581

bool is_continuation(std::uint8_t byte) noexcept
{
    return (byte & 0xC0U) == 0x80U;
}

// Validates strict UTF-8 and appends each code point (as a byte string).
void append_utf8_codepoints(std::string_view text, std::vector<std::string>& out)
{
    std::size_t i = 0;
    while (i < text.size()) {
        const auto lead = static_cast<std::uint8_t>(text[i]);
        std::size_t length = 0;
        if (lead <= 0x7FU) {
            length = 1;
        } else if (lead >= 0xC2U && lead <= 0xDFU) {
            length = 2;
        } else if (lead >= 0xE0U && lead <= 0xEFU) {
            length = 3;
        } else if (lead >= 0xF0U && lead <= 0xF4U) {
            length = 4;
        } else {
            fail(ErrorCode::invalid_argument,
                 "input is not valid UTF-8 (invalid leading byte)");
        }
        if (i + length > text.size()) {
            fail(ErrorCode::invalid_argument, "input ends inside a UTF-8 sequence");
        }
        for (std::size_t j = 1; j < length; ++j) {
            if (!is_continuation(static_cast<std::uint8_t>(text[i + j]))) {
                fail(ErrorCode::invalid_argument,
                     "input is not valid UTF-8 (bad continuation byte)");
            }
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
                fail(ErrorCode::invalid_argument, "UTF-8 code point above U+10FFFF");
            }
        }

        out.emplace_back(text.substr(i, length));
        i += length;
    }
}

std::string normalize_for_sentencepiece(std::string_view text)
{
    std::string normalized;
    normalized.reserve(text.size() + kSentencePieceSpace.size());
    normalized.append(kSentencePieceSpace);
    for (const char ch : text) {
        if (ch == ' ') {
            normalized.append(kSentencePieceSpace);
        } else {
            normalized.push_back(ch);
        }
    }
    return normalized;
}

std::string replace_sentencepiece_space(std::string_view text)
{
    std::string result;
    result.reserve(text.size());
    std::size_t position = 0;
    while (position < text.size()) {
        if (text.compare(position, kSentencePieceSpace.size(), kSentencePieceSpace) == 0) {
            result.push_back(' ');
            position += kSentencePieceSpace.size();
        } else {
            result.push_back(text[position]);
            ++position;
        }
    }
    return result;
}

bool is_valid_byte_token_text(std::string_view text)
{
    if (text.size() != 6 || text[0] != '<' || text[1] != '0' ||
        (text[2] != 'x' && text[2] != 'X') || text[5] != '>') {
        return false;
    }
    return std::isxdigit(static_cast<unsigned char>(text[3])) != 0 &&
           std::isxdigit(static_cast<unsigned char>(text[4])) != 0;
}

int parse_byte_token(std::string_view text)
{
    const auto hex_value = [](char ch) -> int {
        if (ch >= '0' && ch <= '9') {
            return ch - '0';
        }
        if (ch >= 'a' && ch <= 'f') {
            return 10 + ch - 'a';
        }
        return 10 + ch - 'A';
    };
    return hex_value(text[3]) * 16 + hex_value(text[4]);
}

class SentencePieceBpeTokenizer final : public Tokenizer {
public:
    explicit SentencePieceBpeTokenizer(TokenizerSpec spec)
        : spec_(std::move(spec))
    {
        validate_and_index();
    }

    TokenizerKind kind() const noexcept override
    {
        return TokenizerKind::sentencepiece_bpe;
    }

    std::string_view name() const noexcept override { return "llama-sentencepiece-bpe"; }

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
            const auto type = static_cast<TokenType>(spec_.token_types[static_cast<std::size_t>(token)]);
            if (options.skip_special_tokens &&
                (type == TokenType::control || type == TokenType::user_defined)) {
                continue;
            }
            result.append(token_to_piece(token));
        }
        if (options.strip_leading_space && !result.empty() && result.front() == ' ') {
            result.erase(result.begin());
        }
        return result;
    }

    std::string token_to_piece(std::int32_t token) const override
    {
        check_token(token);
        const auto index = static_cast<std::size_t>(token);
        const auto type = static_cast<TokenType>(spec_.token_types[index]);
        if (type == TokenType::byte) {
            const int byte = parse_byte_token(spec_.tokens[index]);
            return std::string(1, static_cast<char>(byte));
        }
        if (type == TokenType::control || type == TokenType::user_defined ||
            type == TokenType::unknown || type == TokenType::unused) {
            return spec_.tokens[index];
        }
        return replace_sentencepiece_space(spec_.tokens[index]);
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

    void encode_plain(std::string_view text, std::vector<std::int32_t>& output) const
    {
        if (text.empty()) {
            return;
        }
        const std::string normalized = normalize_for_sentencepiece(text);
        std::vector<std::string> symbols;
        append_utf8_codepoints(normalized, symbols);

        while (symbols.size() >= 2) {
            float best_score = -std::numeric_limits<float>::infinity();
            std::size_t best_index = 0;
            std::int32_t best_token = -1;
            bool found = false;
            for (std::size_t i = 0; i + 1 < symbols.size(); ++i) {
                std::string candidate = symbols[i];
                candidate.append(symbols[i + 1]);
                const auto it = normal_token_ids_.find(candidate);
                if (it == normal_token_ids_.end()) {
                    continue;
                }
                const float score =
                    spec_.scores[static_cast<std::size_t>(it->second)];
                if (!found || score > best_score) {
                    found = true;
                    best_score = score;
                    best_index = i;
                    best_token = it->second;
                }
            }
            if (!found) {
                break;
            }
            symbols[best_index].append(symbols[best_index + 1]);
            symbols.erase(symbols.begin() + static_cast<std::ptrdiff_t>(best_index) + 1);
            (void)best_token;
        }

        for (const auto& symbol : symbols) {
            const auto it = normal_token_ids_.find(symbol);
            if (it != normal_token_ids_.end()) {
                output.push_back(it->second);
                continue;
            }

            bool all_covered = true;
            std::vector<std::int32_t> fallback;
            for (const unsigned char byte : symbol) {
                const auto byte_it = byte_token_ids_[byte];
                if (byte_it < 0) {
                    all_covered = false;
                    break;
                }
                fallback.push_back(byte_it);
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
                 "text contains a character not representable by this vocabulary "
                 "and no unknown/byte token is available");
        }
    }

    void validate_and_index()
    {
        if (spec_.model != "llama") {
            fail(ErrorCode::unsupported_tokenizer,
                 "tokenizer model '" + spec_.model +
                     "' is not supported (only 'llama' SentencePiece BPE)");
        }
        if (spec_.tokens.empty()) {
            fail(ErrorCode::unsupported_tokenizer, "tokenizer vocabulary is empty");
        }
        if (spec_.scores.size() != spec_.tokens.size()) {
            fail(ErrorCode::unsupported_tokenizer,
                 "tokenizer scores count does not match vocabulary size");
        }
        if (spec_.token_types.size() != spec_.tokens.size()) {
            fail(ErrorCode::unsupported_tokenizer,
                 "tokenizer token_type count does not match vocabulary size");
        }
        if (spec_.tokens.size() >
            static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max())) {
            fail(ErrorCode::unsupported_tokenizer, "vocabulary is too large");
        }
        // Some GGUF writers include a merges array even for model=llama.
        // SentencePiece BPE uses scores, not merges; the array is ignored.
        // The tokenizer kind is never inferred from the presence of merges.

        byte_token_ids_.assign(256, -1);
        special_tokens_.clear();
        normal_token_ids_.reserve(spec_.tokens.size());
        std::unordered_set<std::string> seen_text;

        for (std::size_t i = 0; i < spec_.tokens.size(); ++i) {
            const auto token = static_cast<std::int32_t>(i);
            const auto& text = spec_.tokens[i];
            if (text.empty()) {
                fail(ErrorCode::unsupported_tokenizer,
                     "tokenizer contains an empty token at id " + std::to_string(i));
            }
            if (!std::isfinite(spec_.scores[i])) {
                fail(ErrorCode::unsupported_tokenizer,
                     "tokenizer score is not finite at id " + std::to_string(i));
            }
            const int raw_type = spec_.token_types[i];
            if (raw_type < 0 || raw_type > static_cast<int>(TokenType::byte)) {
                fail(ErrorCode::unsupported_tokenizer,
                     "tokenizer has an unknown token_type at id " + std::to_string(i));
            }
            const auto type = static_cast<TokenType>(raw_type);

            if (!seen_text.insert(text).second) {
                fail(ErrorCode::unsupported_tokenizer,
                     "duplicate token text '" + text + "' in vocabulary");
            }

            switch (type) {
            case TokenType::normal:
                normal_token_ids_.emplace(text, token);
                break;
            case TokenType::byte: {
                if (!is_valid_byte_token_text(text)) {
                    fail(ErrorCode::unsupported_tokenizer,
                         "byte token has malformed text: '" + text + "'");
                }
                const int byte = parse_byte_token(text);
                if (byte_token_ids_[static_cast<std::size_t>(byte)] >= 0) {
                    fail(ErrorCode::unsupported_tokenizer,
                         "duplicate byte token for byte value " + std::to_string(byte));
                }
                byte_token_ids_[static_cast<std::size_t>(byte)] = token;
                break;
            }
            case TokenType::control:
            case TokenType::user_defined:
                special_tokens_.emplace_back(text, token);
                break;
            case TokenType::unknown:
            case TokenType::unused:
                break;
            case TokenType::undefined:
                fail(ErrorCode::unsupported_tokenizer,
                     "token id " + std::to_string(i) + " has undefined token_type");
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
    std::unordered_map<std::string, std::int32_t> normal_token_ids_;
    std::vector<std::int32_t> byte_token_ids_;
    std::vector<std::pair<std::string, std::int32_t>> special_tokens_;
};

} // namespace

std::string_view to_string(TokenizerKind kind) noexcept
{
    switch (kind) {
    case TokenizerKind::sentencepiece_bpe: return "sentencepiece_bpe";
    }
    return "unknown";
}

std::string_view to_string(TokenType type) noexcept
{
    switch (type) {
    case TokenType::undefined: return "undefined";
    case TokenType::normal: return "normal";
    case TokenType::unknown: return "unknown";
    case TokenType::control: return "control";
    case TokenType::user_defined: return "user_defined";
    case TokenType::unused: return "unused";
    case TokenType::byte: return "byte";
    }
    return "invalid";
}

std::unique_ptr<Tokenizer> create_tokenizer(TokenizerSpec spec)
{
    return std::make_unique<SentencePieceBpeTokenizer>(std::move(spec));
}

std::unique_ptr<Tokenizer> create_tokenizer(const GgufModel& model)
{
    const auto vocabulary = model.vocabulary();
    if (!vocabulary) {
        fail(ErrorCode::unsupported_tokenizer,
             "model does not contain tokenizer.ggml.tokens metadata");
    }

    TokenizerSpec spec;
    spec.model = vocabulary->model;
    spec.tokens = vocabulary->tokens;
    spec.scores = vocabulary->scores;
    spec.token_types = vocabulary->token_types;
    spec.merges = vocabulary->merges;
    spec.bos_token_id = vocabulary->bos_token_id;
    spec.eos_token_id = vocabulary->eos_token_id;
    spec.unknown_token_id = vocabulary->unk_token_id;
    spec.padding_token_id = vocabulary->pad_token_id;
    if (vocabulary->add_bos_specified) {
        spec.add_bos = vocabulary->add_bos;
    }
    if (vocabulary->add_eos_specified) {
        spec.add_eos = vocabulary->add_eos;
    }
    return create_tokenizer(std::move(spec));
}

} // namespace nexus::runtime
