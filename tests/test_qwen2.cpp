#include "nexus/runtime/engine.h"
#include "nexus/runtime/error.h"
#include "nexus/runtime/tokenizer.h"

#include "llama_test_model.hpp"
#include "transformer/llama_model.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

using namespace nexus::runtime;

namespace {

// The standard GPT-2 byte-level mapping used by Qwen2. Bytes that are not
// printable map to the Unicode range starting at U+0100.
std::string byte_char(std::uint8_t byte)
{
    static const std::vector<std::string> table = [] {
        std::vector<std::string> result(256);
        std::vector<bool> used(256, false);
        std::vector<std::uint32_t> codepoints(256, 0);
        for (int b = 0x21; b <= 0x7E; ++b) {
            used[static_cast<std::size_t>(b)] = true;
            codepoints[static_cast<std::size_t>(b)] =
                static_cast<std::uint32_t>(b);
        }
        for (int b = 0xA1; b <= 0xAC; ++b) {
            used[static_cast<std::size_t>(b)] = true;
            codepoints[static_cast<std::size_t>(b)] =
                static_cast<std::uint32_t>(b);
        }
        for (int b = 0xAE; b <= 0xFF; ++b) {
            used[static_cast<std::size_t>(b)] = true;
            codepoints[static_cast<std::size_t>(b)] =
                static_cast<std::uint32_t>(b);
        }
        std::uint32_t extra = 0;
        for (int b = 0; b < 256; ++b) {
            if (!used[static_cast<std::size_t>(b)]) {
                codepoints[static_cast<std::size_t>(b)] = 256U + extra;
                ++extra;
            }
        }
        for (int b = 0; b < 256; ++b) {
            std::uint32_t cp = codepoints[static_cast<std::size_t>(b)];
            std::string encoded;
            if (cp <= 0x7FU) {
                encoded.push_back(static_cast<char>(cp));
            } else if (cp <= 0x7FFU) {
                encoded.push_back(static_cast<char>(0xC0U | (cp >> 6U)));
                encoded.push_back(static_cast<char>(0x80U | (cp & 0x3FU)));
            } else {
                encoded.push_back(static_cast<char>(0xE0U | (cp >> 12U)));
                encoded.push_back(
                    static_cast<char>(0x80U | ((cp >> 6U) & 0x3FU)));
                encoded.push_back(static_cast<char>(0x80U | (cp & 0x3FU)));
            }
            result[static_cast<std::size_t>(b)] = encoded;
        }
        return result;
    }();
    return table[byte];
}

TokenizerSpec make_tiny_gpt2_spec()
{
    TokenizerSpec spec;
    spec.model = "gpt2";
    spec.pre = "qwen2";
    for (int byte = 0; byte < 256; ++byte) {
        spec.tokens.push_back(byte_char(static_cast<std::uint8_t>(byte)));
        spec.token_types.push_back(static_cast<std::int32_t>(TokenType::normal));
    }
    // One learned merge: H + e -> He.
    const auto add_normal = [&](std::string text) {
        const auto id = static_cast<std::int32_t>(spec.tokens.size());
        spec.tokens.push_back(std::move(text));
        spec.token_types.push_back(static_cast<std::int32_t>(TokenType::normal));
        return id;
    };
    const std::int32_t he_id = add_normal(byte_char('H') + byte_char('e'));
    spec.merges.push_back(std::string(byte_char('H')) + " " + byte_char('e'));

    const auto add_special = [&](std::string text) {
        const auto id = static_cast<std::int32_t>(spec.tokens.size());
        spec.tokens.push_back(std::move(text));
        spec.token_types.push_back(static_cast<std::int32_t>(TokenType::control));
        return id;
    };
    const std::int32_t im_end = add_special("<|im_end|>");
    add_special("<|im_start|>");
    spec.eos_token_id = im_end;
    spec.bos_token_id = -1;
    spec.unknown_token_id = -1;
    spec.padding_token_id = -1;
    spec.add_bos = false;
    (void)he_id;
    return spec;
}

std::vector<std::int32_t> encode(const Tokenizer& tokenizer, std::string_view text,
                                 bool parse_special = true)
{
    return tokenizer.encode(text, EncodeOptions{false, parse_special});
}

} // namespace

TEST(Gpt2TokenizerTest, AppliesByteLevelMergesAndRoundTrips)
{
    auto tokenizer = create_tokenizer(make_tiny_gpt2_spec());
    ASSERT_NE(tokenizer, nullptr);
    EXPECT_EQ(tokenizer->kind(), TokenizerKind::gpt2_bpe);
    EXPECT_EQ(tokenizer->vocabulary_size(), 259U);

    const auto hello = encode(*tokenizer, "Hello");
    ASSERT_EQ(hello.size(), 4U);
    EXPECT_EQ(hello[0], 256); // "He"
    EXPECT_EQ(tokenizer->decode(hello, DecodeOptions{}), "Hello");

    // UTF-8 and whitespace survive a round trip even when no merge applies.
    const std::string japanese = "日本語 test";
    const auto japanese_ids = encode(*tokenizer, japanese);
    EXPECT_EQ(tokenizer->decode(japanese_ids, DecodeOptions{}), japanese);
}

TEST(Gpt2TokenizerTest, HandlesWhitespaceAndContractions)
{
    auto tokenizer = create_tokenizer(make_tiny_gpt2_spec());
    const auto spaced = encode(*tokenizer, "  Hi");
    EXPECT_EQ(tokenizer->decode(spaced, DecodeOptions{}), "  Hi");

    const std::string text = "I'm don't we'll";
    const auto ids = encode(*tokenizer, text);
    EXPECT_EQ(tokenizer->decode(ids, DecodeOptions{}), text);
}

TEST(Gpt2TokenizerTest, ParsesSpecialTokensOnlyWhenRequested)
{
    auto tokenizer = create_tokenizer(make_tiny_gpt2_spec());
    const auto special = encode(*tokenizer, "<|im_end|>", true);
    ASSERT_EQ(special.size(), 1U);
    EXPECT_EQ(special[0], tokenizer->eos_token_id());
    EXPECT_TRUE(tokenizer->is_special(special[0]));

    const auto literal = encode(*tokenizer, "<|im_end|>", false);
    EXPECT_GT(literal.size(), 1U);
    EXPECT_EQ(tokenizer->decode(literal, DecodeOptions{}), "<|im_end|>");
}

TEST(Gpt2TokenizerTest, AcceptsDeepSeekR1QwenPreTokenizerName)
{
    // DeepSeek-R1-Distill-Qwen GGUF files declare
    // tokenizer.ggml.pre=deepseek-r1-qwen for the same byte-level
    // pre-tokenizer pattern as qwen2.
    auto spec = make_tiny_gpt2_spec();
    spec.pre = "deepseek-r1-qwen";
    auto tokenizer = create_tokenizer(spec);
    ASSERT_NE(tokenizer, nullptr);
    const std::string text = "Hello, 日本語 123!";
    EXPECT_EQ(encode(*tokenizer, text),
              encode(*create_tokenizer(make_tiny_gpt2_spec()), text));
    EXPECT_EQ(tokenizer->decode(encode(*tokenizer, text), DecodeOptions{}),
              text);
}

TEST(Gpt2TokenizerTest, LlamaBpeGroupsNumbersUpToThreeDigits)
{
    // Llama 3 GGUF files declare tokenizer.ggml.pre=llama-bpe. The
    // pattern matches qwen2 except numbers group up to three digits,
    // so a learned "123" merge can only apply under llama-bpe.
    auto spec = make_tiny_gpt2_spec();
    spec.pre = "llama-bpe";
    const auto add_normal = [&](std::string text) {
        const auto id = static_cast<std::int32_t>(spec.tokens.size());
        spec.tokens.push_back(std::move(text));
        spec.token_types.push_back(static_cast<std::int32_t>(TokenType::normal));
        return id;
    };
    add_normal(byte_char('1') + byte_char('2'));
    const std::int32_t digits_id =
        add_normal(byte_char('1') + byte_char('2') + byte_char('3'));
    spec.merges.push_back(std::string(byte_char('1')) + " " + byte_char('2'));
    spec.merges.push_back(byte_char('1') + byte_char('2') + " " +
                          byte_char('3'));
    auto tokenizer = create_tokenizer(spec);
    const auto ids = encode(*tokenizer, "1234");
    ASSERT_EQ(ids.size(), 2U);
    EXPECT_EQ(ids[0], digits_id);
    EXPECT_EQ(tokenizer->decode(ids, DecodeOptions{}), "1234");

    // The same vocabulary under qwen2 pre-tokenization splits every
    // digit, so the merge never applies.
    spec.pre = "qwen2";
    EXPECT_EQ(encode(*create_tokenizer(spec), "1234").size(), 4U);
}

TEST(Gpt2TokenizerTest, RejectsMissingMergesAndUnknownPreTokenizer)
{
    auto spec = make_tiny_gpt2_spec();
    spec.merges.clear();
    EXPECT_THROW((void)create_tokenizer(spec), Error);

    spec = make_tiny_gpt2_spec();
    spec.pre = "llama3";
    EXPECT_THROW((void)create_tokenizer(spec), Error);
}

TEST(Gpt2TokenizerTest, HandlesPunctuationNumbersAndNewlines)
{
    auto tokenizer = create_tokenizer(make_tiny_gpt2_spec());
    const std::vector<std::string> samples = {
        "3.14159",
        "1234 5678",
        "a\tb\nc",
        "!!!???",
        "  \n  ",
        "Hello, world!",
        "mixed 日本語 and English 123!",
        "I'm here, they're there, we'll go",
    };
    for (const auto& text : samples) {
        const auto ids = encode(*tokenizer, text);
        EXPECT_EQ(tokenizer->decode(ids, DecodeOptions{}), text) << text;
    }
}

TEST(Gpt2TokenizerTest, RejectsMalformedVocabularyAndMerges)
{
    auto spec = make_tiny_gpt2_spec();
    spec.tokens.clear();
    spec.token_types.clear();
    EXPECT_THROW((void)create_tokenizer(spec), Error);

    spec = make_tiny_gpt2_spec();
    spec.token_types.pop_back();
    EXPECT_THROW((void)create_tokenizer(spec), Error);

    spec = make_tiny_gpt2_spec();
    spec.tokens[0].clear();
    EXPECT_THROW((void)create_tokenizer(spec), Error);

    spec = make_tiny_gpt2_spec();
    spec.merges.push_back("malformed");
    EXPECT_THROW((void)create_tokenizer(spec), Error);

    spec = make_tiny_gpt2_spec();
    std::string nul_merge = "a";
    nul_merge.push_back('\0');
    nul_merge += " b";
    spec.merges.push_back(nul_merge);
    EXPECT_THROW((void)create_tokenizer(spec), Error);
}

TEST(Qwen2GraphTest, LoadsBiasAndNeoXAndRunsDecodeAndPrefill)
{
    nexus_test::TempModelFile file;
    file.write(nexus_test::build_tiny_qwen2(3));
    auto gguf = GgufModel::open(file.path());
    auto model = detail::LlamaModel::load(gguf);
    ASSERT_NE(model, nullptr);
    EXPECT_TRUE(model->config().attention_bias);
    EXPECT_TRUE(model->config().neox_rope);

    const auto& config = model->config();
    MemoryPool pool{64};
    KVCache cache(config.layer_count, config.head_count_kv, config.head_dim,
                  config.context_length);
    auto workspace = model->allocate_workspace(pool, config.context_length);
    ExecutionContext ctx;

    const Tensor& logits = model->forward_token(1, 0, cache, workspace, ctx);
    ASSERT_EQ(logits.numel(), config.vocabulary_size);
    for (std::size_t i = 0; i < logits.numel(); ++i) {
        EXPECT_TRUE(std::isfinite(logits.f32_data()[i]));
    }

    cache.reset();
    auto batch = model->allocate_batch_workspace(pool, 3,
                                                 config.context_length);
    const std::int32_t tokens[3] = {1, 2, 3};
    const Tensor& batch_logits =
        model->forward_prefill(tokens, 3, 0, cache, batch, ctx, true);
    ASSERT_EQ(batch_logits.numel(), config.vocabulary_size);
    for (std::size_t i = 0; i < batch_logits.numel(); ++i) {
        EXPECT_TRUE(std::isfinite(batch_logits.f32_data()[i]));
    }
}

TEST(Qwen2GraphTest, RejectsIncompleteOrUnexpectedAttentionBias)
{
    nexus_test::TempModelFile missing;
    missing.write(nexus_test::build_tiny_qwen2(3, false));
    auto missing_gguf = GgufModel::open(missing.path());
    EXPECT_THROW((void)detail::LlamaModel::load(missing_gguf), Error);

    nexus_test::TempModelFile extra;
    extra.write(nexus_test::build_tiny_qwen2(3, true, true));
    auto extra_gguf = GgufModel::open(extra.path());
    EXPECT_THROW((void)detail::LlamaModel::load(extra_gguf), Error);
}

// Real Qwen2 model check. Set NEXUS_TEST_QWEN_MODEL to a Qwen2 GGUF to run.
TEST(Qwen2RealModelTest, LoadsTokenizesAndGenerates)
{
    const char* model_path = std::getenv("NEXUS_TEST_QWEN_MODEL");
    if (model_path == nullptr || *model_path == '\0') {
        GTEST_SKIP() << "set NEXUS_TEST_QWEN_MODEL to a Qwen2 GGUF to run";
    }

    EngineOptions options;
    options.backend = BackendPreference::cpu;
    options.context_length = 2048;
    options.threads = 8;
    options.prefill_batch_size = 64;
    auto engine = Engine::load(model_path, options);
    ASSERT_NE(engine, nullptr);

    EXPECT_EQ(engine->info().architecture, "qwen2");
    EXPECT_EQ(engine->tokenizer().kind(), TokenizerKind::gpt2_bpe);
    EXPECT_FALSE(engine->info().add_bos);

    const Tokenizer& tokenizer = engine->tokenizer();

    // Ground truth from llama.cpp's llama-tokenize for this vocabulary.
    if (tokenizer.vocabulary_size() == 151936U) {
        EXPECT_EQ(encode(tokenizer, "Hello world"),
                  (std::vector<std::int32_t>{9707, 1879}));
        EXPECT_EQ(encode(tokenizer, "1234 5678"),
                  (std::vector<std::int32_t>{16, 17, 18, 19, 220, 20, 21, 22, 23}));
    }

    const std::string mixed = "日本語 and English, 123!";
    const auto roundtrip_ids = encode(tokenizer, mixed);
    EXPECT_EQ(tokenizer.decode(roundtrip_ids, DecodeOptions{}), mixed);

    const std::string chat_prompt =
        "<|im_start|>system\nYou are a helpful assistant.<|im_end|>\n"
        "<|im_start|>user\nName the capital of Japan. Answer with one word."
        "<|im_end|>\n<|im_start|>assistant\n";
    if (tokenizer.vocabulary_size() == 151936U) {
        // llama.cpp llama-tokenize ground truth for the same prompt.
        EXPECT_EQ(encode(tokenizer, chat_prompt),
                  (std::vector<std::int32_t>{
                      151644, 8948, 198, 2610, 525, 264, 10950, 17847, 13,
                      151645, 198, 151644, 872, 198, 675, 279, 6722, 315, 6323,
                      13, 21806, 448, 825, 3409, 13, 151645, 198, 151644,
                      77091, 198}));
    }

    const std::string prompt = chat_prompt;
    GenerationConfig config;
    config.max_new_tokens = 16;
    config.sampling.temperature = 0.0F; // greedy
    config.sampling.top_k = 0;
    config.sampling.top_p = 1.0F;
    const GenerationResult result = engine->generate(prompt, config);
    EXPECT_FALSE(result.text.empty());
    EXPECT_GT(result.token_ids.size(), 0U);
    if (tokenizer.vocabulary_size() == 151936U) {
        EXPECT_NE(result.text.find("Tokyo"), std::string::npos)
            << "greedy Qwen2 output: " << result.text;
    }
    EXPECT_TRUE(result.finish_reason == FinishReason::eos ||
                result.finish_reason == FinishReason::max_tokens ||
                result.finish_reason == FinishReason::stop_sequence);
}

// Real Qwen2 GPU check: attention bias and NeoX RoPE on Vulkan.
TEST(Qwen2VulkanModelTest, GeneratesTokyoAndJapaneseOnGpu)
{
    const char* model_path = std::getenv("NEXUS_TEST_QWEN_MODEL");
    if (model_path == nullptr || *model_path == '\0') {
        GTEST_SKIP() << "set NEXUS_TEST_QWEN_MODEL to a Qwen2 GGUF to run";
    }

    EngineOptions options;
    options.backend = BackendPreference::vulkan;
    options.context_length = 2048;
    options.threads = 8;
    options.prefill_batch_size = 32;
    std::unique_ptr<Engine> engine;
    try {
        engine = Engine::load(model_path, options);
    } catch (const Error& error) {
        if (error.code() == ErrorCode::backend_unavailable) {
            GTEST_SKIP() << "Vulkan unavailable: " << error.what();
        }
        throw;
    }
    ASSERT_NE(engine, nullptr);
    EXPECT_EQ(engine->info().architecture, "qwen2");
    EXPECT_GT(engine->info().gpu_layers, 0U);

    GenerationConfig config;
    config.max_new_tokens = 16;
    config.sampling.temperature = 0.0F;
    config.sampling.top_k = 0;
    config.sampling.top_p = 1.0F;
    const std::string english =
        "<|im_start|>system\nYou are a helpful assistant.<|im_end|>\n"
        "<|im_start|>user\nName the capital of Japan. Answer with one word."
        "<|im_end|>\n<|im_start|>assistant\n";
    const GenerationResult result = engine->generate(english, config);
    EXPECT_NE(result.text.find("Tokyo"), std::string::npos)
        << "greedy Vulkan output: " << result.text;

    config.max_new_tokens = 32;
    const std::string japanese =
        "<|im_start|>system\nYou are a helpful assistant.<|im_end|>\n"
        "<|im_start|>user\n「ありがとう」を英語に翻訳してください。<|im_end|>\n"
        "<|im_start|>assistant\n";
    const GenerationResult jp = engine->generate(japanese, config);
    EXPECT_NE(jp.text.find("thank you"), std::string::npos)
        << "greedy Vulkan Japanese output: " << jp.text;
}
