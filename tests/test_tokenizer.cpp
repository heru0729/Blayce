#include "nexus/runtime/error.h"
#include "nexus/runtime/gguf.h"
#include "nexus/runtime/tokenizer.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

using namespace nexus::runtime;

namespace {

void add_token(TokenizerSpec& spec, std::string text, TokenType type, float score)
{
    spec.tokens.push_back(std::move(text));
    spec.token_types.push_back(static_cast<std::int32_t>(type));
    spec.scores.push_back(score);
}

// A deliberately small but complete SentencePiece-style vocabulary:
// <unk>, <s>, </s>, all 256 byte-fallback tokens, and a few normal pieces.
// IDs are used in the expected token sequences below.
TokenizerSpec make_spec(bool include_bytes = true)
{
    TokenizerSpec spec;
    spec.model = "llama";
    add_token(spec, "<unk>", TokenType::unknown, 0.0F);
    add_token(spec, "<s>", TokenType::control, 0.0F);
    add_token(spec, "</s>", TokenType::control, 0.0F);
    if (include_bytes) {
        for (int byte = 0; byte < 256; ++byte) {
            char text[7]{};
            std::snprintf(text, sizeof(text), "<0x%02X>", static_cast<unsigned>(byte));
            add_token(spec, text, TokenType::byte, 0.0F);
        }
    }
    add_token(spec, "▁", TokenType::normal, -0.0F);   // 259
    add_token(spec, "▁H", TokenType::normal, -1.0F);  // 260
    add_token(spec, "▁He", TokenType::normal, -2.0F); // 261
    add_token(spec, "e", TokenType::normal, -3.0F);   // 262
    add_token(spec, "l", TokenType::normal, -4.0F);   // 263
    add_token(spec, "ll", TokenType::normal, -5.0F);  // 264
    add_token(spec, "o", TokenType::normal, -6.0F);   // 265
    add_token(spec, "▁w", TokenType::normal, -7.0F);  // 266
    add_token(spec, "or", TokenType::normal, -8.0F);  // 267
    add_token(spec, "ld", TokenType::normal, -9.0F);  // 268
    add_token(spec, "▁world", TokenType::normal, -10.0F); // 269
    add_token(spec, "▁a", TokenType::normal, -11.0F);     // 270
    add_token(spec, "a", TokenType::normal, -12.0F);      // 271
    add_token(spec, "▁A", TokenType::normal, -13.0F);     // 272
    add_token(spec, "A", TokenType::normal, -14.0F);      // 273
    add_token(spec, "▁B", TokenType::normal, -15.0F);     // 274
    add_token(spec, "B", TokenType::normal, -16.0F);      // 275
    add_token(spec, "stop", TokenType::normal, -17.0F);   // 276
    add_token(spec, "▁stop", TokenType::normal, -18.0F);  // 277
    spec.bos_token_id = 1;
    spec.eos_token_id = 2;
    spec.unknown_token_id = 0;
    spec.add_bos = true;
    return spec;
}

std::vector<std::int32_t> encode(const Tokenizer& tokenizer, std::string_view text,
                                 bool add_bos = false, bool parse_special = true)
{
    return tokenizer.encode(text, EncodeOptions{add_bos, parse_special});
}

} // namespace

TEST(TokenizerTest, EncodesSentencePieceBpePieces)
{
    auto tokenizer = create_tokenizer(make_spec());
    EXPECT_EQ(tokenizer->kind(), TokenizerKind::sentencepiece_bpe);
    EXPECT_EQ(tokenizer->vocabulary_size(), 278U);
    EXPECT_EQ(tokenizer->bos_token_id(), 1);
    EXPECT_EQ(tokenizer->eos_token_id(), 2);

    EXPECT_EQ(encode(*tokenizer, "Hello"), (std::vector<std::int32_t>{261, 264, 265}));
    EXPECT_EQ(encode(*tokenizer, "world"), (std::vector<std::int32_t>{266, 267, 268}));
    EXPECT_EQ(encode(*tokenizer, " a"), (std::vector<std::int32_t>{259, 270}));
    EXPECT_EQ(encode(*tokenizer, "▁"), (std::vector<std::int32_t>{259, 259}));

    EXPECT_EQ(encode(*tokenizer, "Hello", true),
              (std::vector<std::int32_t>{1, 261, 264, 265}));
}

TEST(TokenizerTest, ByteFallbackAndUtf8)
{
    auto tokenizer = create_tokenizer(make_spec());
    // "é" is not in the normal vocabulary; it must use C3 A9 byte tokens.
    EXPECT_EQ(encode(*tokenizer, "é"), (std::vector<std::int32_t>{259, 198, 172}));
    // Newline/tab are byte tokens, not SentencePiece spaces.
    EXPECT_EQ(encode(*tokenizer, "\n"), (std::vector<std::int32_t>{259, 13}));
    EXPECT_EQ(encode(*tokenizer, "\t"), (std::vector<std::int32_t>{259, 12}));
    // Space is normalized to U+2581, not a byte.
    EXPECT_EQ(encode(*tokenizer, "a a"), (std::vector<std::int32_t>{270, 270}));
}

TEST(TokenizerTest, SpecialTokensAreParsedAndBypassBpe)
{
    auto tokenizer = create_tokenizer(make_spec());
    EXPECT_EQ(encode(*tokenizer, "A<s>B"),
              (std::vector<std::int32_t>{272, 1, 274}));
    EXPECT_EQ(encode(*tokenizer, "A<s>B", true),
              (std::vector<std::int32_t>{1, 272, 1, 274}));
    EXPECT_EQ(encode(*tokenizer, "<s>"), (std::vector<std::int32_t>{1}));
    EXPECT_EQ(encode(*tokenizer, "</s>"), (std::vector<std::int32_t>{2}));

    const auto no_parse = encode(*tokenizer, "A<s>B", false, false);
    for (const auto id : no_parse) {
        EXPECT_NE(id, 1);
        EXPECT_NE(id, 2);
    }
}

TEST(TokenizerTest, DecodeAndPieces)
{
    auto tokenizer = create_tokenizer(make_spec());
    EXPECT_EQ(tokenizer->token_to_piece(261), " He");
    EXPECT_EQ(tokenizer->raw_token_text(261), "▁He");
    EXPECT_EQ(tokenizer->token_to_piece(1), "<s>");
    EXPECT_EQ(tokenizer->token_to_piece(3 + 10), "\n");
    EXPECT_EQ(tokenizer->token_to_piece(3 + 0xE9), "\xE9");
    EXPECT_EQ(tokenizer->decode(std::vector<std::int32_t>{261, 264, 265}, {}),
              "Hello");
    EXPECT_EQ(tokenizer->decode(std::vector<std::int32_t>{1, 272, 2}, {}), "A");
    EXPECT_EQ(tokenizer->decode(std::vector<std::int32_t>{1, 272, 2},
                                DecodeOptions{false, true}),
              "<s> A</s>");
    EXPECT_EQ(tokenizer->decode(std::vector<std::int32_t>{198, 172}, {}), "é");
}

TEST(TokenizerTest, UnknownTokenFallbackWithoutByteTokens)
{
    auto spec = make_spec(false);
    auto tokenizer = create_tokenizer(spec);
    EXPECT_EQ(encode(*tokenizer, "é"), (std::vector<std::int32_t>{3, 0}));
}

TEST(TokenizerTest, InvalidUtf8IsRejected)
{
    auto tokenizer = create_tokenizer(make_spec());
    const std::string invalid("\xFF", 1);
    EXPECT_THROW(encode(*tokenizer, invalid), Error);
    const std::string truncated("\xE6\x97", 2);
    EXPECT_THROW(encode(*tokenizer, truncated), Error);
    EXPECT_THROW(encode(*tokenizer, std::string("\xED\xA0\x80", 3)), Error);
}

TEST(TokenizerTest, InvalidMetadataIsRejected)
{
    auto spec = make_spec();
    spec.model = "gpt2";
    EXPECT_THROW(create_tokenizer(spec), Error);

    spec = make_spec();
    spec.scores.pop_back();
    EXPECT_THROW(create_tokenizer(spec), Error);

    spec = make_spec();
    spec.tokens.push_back("duplicate");
    spec.scores.push_back(1.0F);
    spec.token_types.push_back(static_cast<std::int32_t>(TokenType::normal));
    spec.tokens.push_back("duplicate");
    spec.scores.push_back(2.0F);
    spec.token_types.push_back(static_cast<std::int32_t>(TokenType::normal));
    EXPECT_THROW(create_tokenizer(spec), Error);

    spec = make_spec();
    spec.bos_token_id = 99999;
    EXPECT_THROW(create_tokenizer(spec), Error);

    spec = make_spec();
    spec.tokens.clear();
    spec.scores.clear();
    spec.token_types.clear();
    EXPECT_THROW(create_tokenizer(spec), Error);
}

TEST(TokenizerTest, ExtraMergesAreIgnoredForLlamaSpm)
{
    auto spec = make_spec();
    spec.merges = {"a b", "c d"};
    auto tokenizer = create_tokenizer(spec);
    EXPECT_EQ(encode(*tokenizer, "Hello"),
              (std::vector<std::int32_t>{261, 264, 265}));
}

TEST(TokenizerTest, AddBosWithoutBosIdIsRejected)
{
    auto spec = make_spec();
    spec.bos_token_id = -1;
    auto tokenizer = create_tokenizer(spec);
    EXPECT_THROW(encode(*tokenizer, "Hello", true), Error);
}

TEST(TokenizerTest, RealModelMatchesReferenceTokenizerWhenAvailable)
{
    const char* model_path = std::getenv("NEXUS_TEST_MODEL");
    if (model_path == nullptr || *model_path == '\0') {
        GTEST_SKIP() << "set NEXUS_TEST_MODEL to run reference tokenizer checks";
    }

    auto model = GgufModel::open(model_path);
    auto tokenizer = create_tokenizer(*model);
    ASSERT_NE(tokenizer, nullptr);

    // Reference: llama.cpp b12859 llama-tokenize on stories260K.gguf.
    EXPECT_EQ(encode(*tokenizer, "Hello world", true),
              (std::vector<std::int32_t>{1, 346, 306, 414, 263, 304, 341}));
    EXPECT_EQ(encode(*tokenizer, "Once upon a time", true),
              (std::vector<std::int32_t>{1, 403, 407, 261, 378}));
    EXPECT_EQ(encode(*tokenizer, "The cat sat on the mat.", false),
              (std::vector<std::int32_t>{291, 280, 294, 262, 294, 353, 265, 284,
                                         294, 426}));
    EXPECT_EQ(encode(*tokenizer, "  Hello  world  ", false),
              (std::vector<std::int32_t>{410, 410, 346, 306, 414, 410, 263, 304,
                                         341, 410, 410}));
    EXPECT_EQ(encode(*tokenizer, "A<s>B", false),
              (std::vector<std::int32_t>{410, 447, 1, 368}));
}
