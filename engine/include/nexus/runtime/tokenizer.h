#pragma once

#include "nexus/runtime/gguf.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace nexus::runtime {

enum class TokenizerKind {
    sentencepiece_bpe,
    gpt2_bpe,
};

std::string_view to_string(TokenizerKind kind) noexcept;

enum class TokenType : std::int32_t {
    undefined = 0,
    normal = 1,
    unknown = 2,
    control = 3,
    user_defined = 4,
    unused = 5,
    byte = 6,
};

std::string_view to_string(TokenType type) noexcept;

// Tokenizer metadata as stored in GGUF. Unlike the generic GgufModel data
// structures, this is validated before use. Unknown tokenizer models are
// rejected rather than guessed.
struct TokenizerSpec {
    std::string model; // e.g. "llama" (SentencePiece BPE), "gpt2" (byte-level BPE)
    std::string pre;   // GGUF tokenizer.ggml.pre pre-tokenizer hint, e.g. "qwen2"
    std::vector<std::string> tokens;
    std::vector<float> scores;
    std::vector<std::int32_t> token_types;
    std::vector<std::string> merges; // used by GPT-2 byte-level BPE; unused by SentencePiece
    std::int32_t bos_token_id = -1;
    std::int32_t eos_token_id = -1;
    std::int32_t unknown_token_id = -1;
    std::int32_t padding_token_id = -1;
    std::optional<bool> add_bos;
    std::optional<bool> add_eos;
    // SentencePiece dummy space prefix (tokenizer.ggml.add_space_prefix).
    // Unspecified keeps the historical default of adding the prefix;
    // Gemma2 GGUF declares false.
    std::optional<bool> add_space_prefix;
};

struct EncodeOptions {
    bool add_bos = false;
    bool parse_special_tokens = true;
};

struct DecodeOptions {
    bool skip_special_tokens = true;
    bool strip_leading_space = true;
};

class Tokenizer {
public:
    virtual ~Tokenizer() = default;

    virtual TokenizerKind kind() const noexcept = 0;
    virtual std::string_view name() const noexcept = 0;

    // Throws Error(invalid_argument) for invalid UTF-8, invalid special-token
    // configuration, or when an unknown character cannot be represented.
    virtual std::vector<std::int32_t> encode(std::string_view text,
                                             const EncodeOptions& options) const = 0;

    // Concatenates token pieces. Byte tokens are emitted as raw bytes; callers
    // that need valid UTF-8 streaming should use token_to_piece() and buffer
    // incomplete sequences themselves.
    virtual std::string decode(std::span<const std::int32_t> tokens,
                               const DecodeOptions& options) const = 0;

    // Human-readable/streaming piece. SentencePiece's U+2581 marker becomes a
    // space; byte tokens yield their raw byte; special tokens yield their
    // literal metadata text.
    virtual std::string token_to_piece(std::int32_t token) const = 0;

    virtual std::string_view raw_token_text(std::int32_t token) const = 0;
    virtual TokenType token_type(std::int32_t token) const = 0;

    virtual bool is_special(std::int32_t token) const noexcept = 0;
    virtual bool is_byte(std::int32_t token) const noexcept = 0;

    virtual std::int32_t bos_token_id() const noexcept = 0;
    virtual std::int32_t eos_token_id() const noexcept = 0;
    virtual std::int32_t unknown_token_id() const noexcept = 0;
    virtual std::int32_t padding_token_id() const noexcept = 0;

    virtual std::size_t vocabulary_size() const noexcept = 0;
    virtual std::optional<bool> metadata_add_bos() const noexcept = 0;
    virtual std::optional<bool> metadata_add_eos() const noexcept = 0;

    virtual const TokenizerSpec& spec() const noexcept = 0;
};

// Factory for a GGUF model's tokenizer metadata. Throws
// Error(unsupported_tokenizer) for tokenizer models not implemented here.
std::unique_ptr<Tokenizer> create_tokenizer(const GgufModel& model);

// Factory for pre-loaded/validated metadata (also used by tests and SDK).
std::unique_ptr<Tokenizer> create_tokenizer(TokenizerSpec spec);

} // namespace nexus::runtime
