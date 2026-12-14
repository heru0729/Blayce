#include "nexus/runtime/chat_template.h"
#include "nexus/runtime/engine.h"
#include "nexus/runtime/error.h"
#include "nexus/runtime/registry.h"
#include "nexus/runtime/tokenizer.h"

#include "llama_test_model.hpp"
#include "transformer/attention.hpp"
#include "transformer/llama_model.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <vector>

using namespace nexus::runtime;

namespace {

std::vector<float> decode_logits(detail::LlamaModel& model,
                                 const std::vector<std::int32_t>& tokens,
                                 std::uint32_t context_capacity)
{
    const auto& config = model.config();
    MemoryPool pool{64};
    KVCache cache(config.layer_count, config.head_count_kv, config.head_dim,
                  context_capacity);
    auto workspace = model.allocate_workspace(pool, context_capacity);
    ExecutionContext ctx;
    std::vector<float> logits;
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        const Tensor& out = model.forward_token(
            tokens[i], static_cast<std::uint32_t>(i), cache, workspace, ctx);
        logits.assign(out.f32_data(), out.f32_data() + out.numel());
    }
    return logits;
}

std::vector<float> prefill_logits(detail::LlamaModel& model,
                                  const std::vector<std::int32_t>& tokens,
                                  std::uint32_t context_capacity)
{
    const auto& config = model.config();
    MemoryPool pool{64};
    KVCache cache(config.layer_count, config.head_count_kv, config.head_dim,
                  context_capacity);
    auto batch = model.allocate_batch_workspace(
        pool, static_cast<std::uint32_t>(tokens.size()), context_capacity);
    ExecutionContext ctx;
    const Tensor& out = model.forward_prefill(
        tokens.data(), static_cast<std::uint32_t>(tokens.size()), 0, cache,
        batch, ctx, true);
    return {out.f32_data(), out.f32_data() + out.numel()};
}

void expect_finite(const std::vector<float>& values)
{
    ASSERT_FALSE(values.empty());
    for (const float value : values) {
        EXPECT_TRUE(std::isfinite(value));
    }
}

void expect_close(const std::vector<float>& a, const std::vector<float>& b,
                  float tolerance)
{
    ASSERT_EQ(a.size(), b.size());
    for (std::size_t i = 0; i < a.size(); ++i) {
        EXPECT_NEAR(a[i], b[i], tolerance) << "index " << i;
    }
}

} // namespace

TEST(Gemma2GraphTest, LoadsTiedPostNormSoftcapAndRunsDecodeAndPrefill)
{
    nexus_test::TempModelFile file;
    nexus_test::TinyGemma2Options options;
    options.final_softcap = 0.75F; // small cap so the bound is observable
    options.attn_softcap = 0.5F;
    file.write(nexus_test::build_tiny_gemma2(options));

    auto gguf = GgufModel::open(file.path());
    EXPECT_TRUE(gguf->inference_status().ready)
        << gguf->inference_status().reason;
    EXPECT_TRUE(architecture_inference_implemented("gemma2"));

    auto model = detail::LlamaModel::load(gguf);
    const auto& config = model->config();
    EXPECT_EQ(config.arch, detail::DecoderArch::gemma2);
    EXPECT_EQ(config.head_dim, nexus_test::kGemmaHeadDim);
    EXPECT_EQ(config.q_dim, nexus_test::kHeads * nexus_test::kGemmaHeadDim);
    EXPECT_TRUE(config.tied_output);
    EXPECT_TRUE(config.post_attention_norm);
    EXPECT_TRUE(config.post_ffn_norm);
    EXPECT_TRUE(config.neox_rope);
    EXPECT_EQ(config.ffn_activation, detail::FfnActivation::gelu_tanh);
    EXPECT_NEAR(config.embedding_scale,
                std::sqrt(static_cast<float>(config.embedding_length)),
                1.0e-6F);
    EXPECT_FLOAT_EQ(config.attn_logit_softcapping, 0.5F);
    EXPECT_FLOAT_EQ(config.final_logit_softcapping, 0.75F);
    EXPECT_EQ(config.sliding_window, 2U);
    EXPECT_FALSE(config.vulkan_supported);

    const std::vector<std::int32_t> tokens = {2, 4, 6, 5, 7, 4};
    const auto decoded = decode_logits(*model, tokens, config.context_length);
    expect_finite(decoded);
    for (const float logit : decoded) {
        EXPECT_LE(std::abs(logit), 0.75F + 1.0e-6F);
    }
    const auto prefilled =
        prefill_logits(*model, tokens, config.context_length);
    expect_finite(prefilled);
    expect_close(decoded, prefilled, 1.0e-5F);
}

TEST(Gemma2GraphTest, RejectsMissingPostNormAndBiasTensors)
{
    nexus_test::TinyGemma2Options missing;
    missing.omit_post_norm = true;
    nexus_test::TempModelFile missing_file;
    missing_file.write(nexus_test::build_tiny_gemma2(missing));
    auto missing_gguf = GgufModel::open(missing_file.path());
    EXPECT_FALSE(missing_gguf->inference_status().ready);
    EXPECT_THROW((void)detail::LlamaModel::load(missing_gguf), Error);

    nexus_test::TinyGemma2Options biased;
    biased.extra_bias = true;
    nexus_test::TempModelFile biased_file;
    biased_file.write(nexus_test::build_tiny_gemma2(biased));
    auto biased_gguf = GgufModel::open(biased_file.path());
    EXPECT_FALSE(biased_gguf->inference_status().ready);
    EXPECT_THROW((void)detail::LlamaModel::load(biased_gguf), Error);
}

TEST(Gemma2GraphTest, UntiedOutputWeightAlsoLoads)
{
    nexus_test::TinyGemma2Options options;
    options.include_output = true;
    nexus_test::TempModelFile file;
    file.write(nexus_test::build_tiny_gemma2(options));
    auto gguf = GgufModel::open(file.path());
    auto model = detail::LlamaModel::load(gguf);
    EXPECT_FALSE(model->config().tied_output);
    expect_finite(decode_logits(*model, {2, 4, 6},
                                 model->config().context_length));
}

TEST(AttentionOptionsTest, SlidingWindowMasksOlderPositions)
{
    // One head, head_dim 2, zero queries/keys: attention is uniform over
    // the visible positions. Values encode their position.
    KVCache cache(1, 1, 2, 8);
    for (std::uint32_t pos = 0; pos < 4; ++pos) {
        const float key[2] = {0.0F, 0.0F};
        const float value[2] = {static_cast<float>(pos), 0.0F};
        cache.write(0, pos, key, value);
    }
    const float query[2] = {0.0F, 0.0F};
    float scores[8] = {};
    float out[2] = {};

    detail::AttentionOptions window;
    window.sliding_window = 2;
    detail::attention_last_token(query, 3, 0, cache, 1, 1, 2, 1.0F, scores,
                                 out, window);
    EXPECT_NEAR(out[0], 2.5F, 1.0e-6F); // mean of positions 2 and 3

    detail::attention_last_token(query, 3, 0, cache, 1, 1, 2, 1.0F, scores,
                                 out, detail::AttentionOptions{});
    EXPECT_NEAR(out[0], 1.5F, 1.0e-6F); // mean of positions 0..3
}

TEST(AttentionOptionsTest, LogitSoftcappingBoundsScores)
{
    KVCache cache(1, 1, 1, 4);
    const float key0[1] = {100.0F};
    const float key1[1] = {-100.0F};
    const float value0[1] = {1.0F};
    const float value1[1] = {0.0F};
    cache.write(0, 0, key0, value0);
    cache.write(0, 1, key1, value1);
    const float query[1] = {1.0F};
    float scores[4] = {};
    float out[1] = {};

    detail::AttentionOptions capped;
    capped.logit_softcapping = 0.5F;
    detail::attention_last_token(query, 1, 0, cache, 1, 1, 1, 1.0F, scores,
                                 out, capped);
    // Scores become +/-0.5*tanh(200) ~= +/-0.5, so the weight on value0
    // is sigmoid(1) ~= 0.731 instead of ~1 without capping.
    EXPECT_NEAR(out[0], 0.7310586F, 1.0e-5F);
}

TEST(RopeFactorsTest, LongRopeFactorsDivideAnglesAndScaleCosSin)
{
    // NeoX, one head, rope_dim 2: pair (x0, x1) rotates by
    // position / factor, with cos/sin multiplied by attn_factor.
    float data[2] = {1.0F, 0.0F};
    const float factors[1] = {2.0F};
    detail::RopeFactors rope_factors;
    rope_factors.factors = factors;
    rope_factors.attn_factor = 1.5F;
    detail::apply_rope(data, 1, 2, 2, 2, 10000.0F, detail::RopeLayout::neox,
                       rope_factors);
    EXPECT_NEAR(data[0], 1.5F * std::cos(1.0F), 1.0e-6F);
    EXPECT_NEAR(data[1], 1.5F * std::sin(1.0F), 1.0e-6F);

    float invalid[2] = {1.0F, 0.0F};
    const float bad_factors[1] = {0.0F};
    detail::RopeFactors bad;
    bad.factors = bad_factors;
    EXPECT_THROW(detail::apply_rope(invalid, 1, 2, 2, 1, 10000.0F,
                                    detail::RopeLayout::neox, bad),
                 Error);
}

TEST(Phi3GraphTest, LoadsFusedQkvGateUpLongRopeAndRuns)
{
    nexus_test::TempModelFile file;
    file.write(nexus_test::build_tiny_phi3());

    auto gguf = GgufModel::open(file.path());
    EXPECT_TRUE(gguf->inference_status().ready)
        << gguf->inference_status().reason;
    EXPECT_TRUE(architecture_inference_implemented("phi3"));

    auto model = detail::LlamaModel::load(gguf);
    const auto& config = model->config();
    EXPECT_EQ(config.arch, detail::DecoderArch::phi3);
    EXPECT_TRUE(config.fused_qkv);
    EXPECT_TRUE(config.fused_gate_up);
    EXPECT_FALSE(config.tied_output);
    EXPECT_TRUE(config.neox_rope);
    EXPECT_FALSE(config.vulkan_supported);
    EXPECT_EQ(config.rope_factors_short.size(),
              config.rope_dimension_count / 2U);
    EXPECT_EQ(config.rope_factors_long.size(),
              config.rope_dimension_count / 2U);
    EXPECT_EQ(config.rope_original_context_length,
              nexus_test::kPhiOriginalContext);
    EXPECT_NEAR(config.rope_attn_factor, 1.190238F, 1.0e-6F);
    // Declared window (1024) exceeds the context: accepted, never masks.
    EXPECT_EQ(config.sliding_window, 1024U);

    const std::vector<std::int32_t> tokens = {4, 6, 5, 7, 4, 6};
    const auto decoded = decode_logits(*model, tokens, config.context_length);
    expect_finite(decoded);
    const auto prefilled =
        prefill_logits(*model, tokens, config.context_length);
    expect_close(decoded, prefilled, 1.0e-5F);
}

TEST(Phi3GraphTest, OptionalBiasesTiedOutputAndPartialRopeLoad)
{
    nexus_test::TinyPhi3Options options;
    options.include_biases = true;
    options.tied_output = true;
    options.rope_dim = 2; // partial RoPE: half of head_dim 4
    nexus_test::TempModelFile file;
    file.write(nexus_test::build_tiny_phi3(options));
    auto gguf = GgufModel::open(file.path());
    EXPECT_TRUE(gguf->inference_status().ready)
        << gguf->inference_status().reason;
    auto model = detail::LlamaModel::load(gguf);
    EXPECT_TRUE(model->config().tied_output);
    EXPECT_EQ(model->config().rope_dimension_count, 2U);
    expect_finite(decode_logits(*model, {4, 6, 5},
                                 model->config().context_length));
}

TEST(Phi3GraphTest, LongRopeFactorsSelectedByAllocatedContext)
{
    nexus_test::TempModelFile file;
    file.write(nexus_test::build_tiny_phi3());
    auto gguf = GgufModel::open(file.path());
    auto model = detail::LlamaModel::load(gguf);

    const std::vector<std::int32_t> tokens = {4, 6, 5};
    // Allocated context within the original length: short factors.
    const auto short_context =
        decode_logits(*model, tokens, nexus_test::kPhiOriginalContext);
    // Allocated context beyond it: long factors + attention factor.
    const auto long_context =
        decode_logits(*model, tokens, model->config().context_length);
    expect_finite(short_context);
    expect_finite(long_context);
    float max_difference = 0.0F;
    for (std::size_t i = 0; i < short_context.size(); ++i) {
        max_difference =
            std::max(max_difference, std::abs(short_context[i] - long_context[i]));
    }
    EXPECT_GT(max_difference, 1.0e-4F);
}

TEST(GemmaPhiEngineTest, Gemma2EngineGeneratesOnCpu)
{
    nexus_test::TempModelFile file;
    file.write(nexus_test::build_tiny_gemma2());
    EngineOptions options;
    options.backend = BackendPreference::cpu;
    options.context_length = nexus_test::kContext;
    auto engine = Engine::load(file.path(), options);
    ASSERT_NE(engine, nullptr);
    EXPECT_EQ(engine->info().architecture, "gemma2");
    EXPECT_EQ(engine->info().chat_template, ChatTemplateKind::gemma);
    EXPECT_TRUE(engine->info().add_bos);

    GenerationConfig config;
    config.max_new_tokens = 4;
    config.sampling.temperature = 0.0F;
    const GenerationResult result = engine->generate("a", config);
    EXPECT_GT(result.token_ids.size(), 0U);
}

TEST(GemmaPhiEngineTest, Phi3EngineGeneratesOnCpu)
{
    nexus_test::TempModelFile file;
    file.write(nexus_test::build_tiny_phi3());
    EngineOptions options;
    options.backend = BackendPreference::cpu;
    options.context_length = nexus_test::kContext;
    auto engine = Engine::load(file.path(), options);
    ASSERT_NE(engine, nullptr);
    EXPECT_EQ(engine->info().architecture, "phi3");
    EXPECT_EQ(engine->info().chat_template, ChatTemplateKind::phi3);
    EXPECT_FALSE(engine->info().add_bos);

    GenerationConfig config;
    config.max_new_tokens = 4;
    config.sampling.temperature = 0.0F;
    const GenerationResult result = engine->generate("a", config);
    EXPECT_GT(result.token_ids.size(), 0U);
}

TEST(GemmaPhiEngineTest, ExplicitVulkanRequestFailsInsteadOfWrongResults)
{
    // On a CPU-only build this also fails (no Vulkan backend at all); on a
    // Vulkan build it must fail because the GPU graph does not implement
    // gemma2/phi3. Automatic selection falls back to CPU (covered by the
    // CPU tests above through BackendPreference::cpu; the automatic path
    // needs a Vulkan device to exercise the fallback branch).
    nexus_test::TempModelFile file;
    file.write(nexus_test::build_tiny_phi3());
    EngineOptions options;
    options.backend = BackendPreference::vulkan;
    options.context_length = nexus_test::kContext;
    EXPECT_THROW((void)Engine::load(file.path(), options), Error);
}

TEST(SentencePieceSpacePrefixTest, AddSpacePrefixFalseSkipsDummyPrefix)
{
    TokenizerSpec spec;
    spec.model = "llama";
    spec.tokens = {"<unk>", "<bos>", "<eos>", "a", "▁a", "▁"};
    spec.scores = {0.0F, 0.0F, 0.0F, -1.0F, -2.0F, -3.0F};
    spec.token_types = {2, 3, 3, 1, 1, 1};
    spec.bos_token_id = 1;
    spec.eos_token_id = 2;
    spec.unknown_token_id = 0;

    spec.add_space_prefix = false;
    auto no_prefix = create_tokenizer(spec);
    EXPECT_EQ(no_prefix->encode("a", EncodeOptions{false, true}),
              (std::vector<std::int32_t>{3}));
    EXPECT_EQ(no_prefix->encode(" a", EncodeOptions{false, true}),
              (std::vector<std::int32_t>{4}));

    spec.add_space_prefix = true;
    auto with_prefix = create_tokenizer(spec);
    EXPECT_EQ(with_prefix->encode("a", EncodeOptions{false, true}),
              (std::vector<std::int32_t>{4}));
}

TEST(Phi3ChatTemplateTest, DetectsAndFormats)
{
    EXPECT_EQ(detect_chat_template("<|system|>\n{{ system }}<|end|>", "", "")
                  .kind,
              ChatTemplateKind::phi3);
    EXPECT_EQ(detect_chat_template("", "phi3", "").kind,
              ChatTemplateKind::phi3);
    EXPECT_EQ(format_chat_prompt(ChatTemplateKind::phi3, "Be brief.", "Hi"),
              "<|system|>\nBe brief.<|end|>\n<|user|>\nHi<|end|>\n"
              "<|assistant|>\n");
    const std::vector<ChatTurn> turns = {
        {ChatRole::user, "Hi"},
        {ChatRole::assistant, "Hello"},
        {ChatRole::user, "Again"},
    };
    EXPECT_EQ(format_chat_messages(ChatTemplateKind::phi3, turns),
              "<|user|>\nHi<|end|>\n<|assistant|>\nHello<|end|>\n"
              "<|user|>\nAgain<|end|>\n<|assistant|>\n");
}

// Real-model checks. These stay skipped until the actual GGUF files are
// available locally; synthetic tests above do not validate real weights.
TEST(Gemma2RealModelTest, LoadsAndGenerates)
{
    const char* model_path = std::getenv("NEXUS_TEST_GEMMA2_MODEL");
    if (model_path == nullptr || *model_path == '\0') {
        GTEST_SKIP() << "set NEXUS_TEST_GEMMA2_MODEL to a Gemma2 GGUF to run";
    }
    EngineOptions options;
    options.backend = BackendPreference::cpu;
    options.context_length = 2048;
    auto engine = Engine::load(model_path, options);
    ASSERT_NE(engine, nullptr);
    EXPECT_EQ(engine->info().architecture, "gemma2");
    GenerationConfig config;
    config.max_new_tokens = 16;
    config.sampling.temperature = 0.0F;
    const GenerationResult result = engine->generate(
        "<start_of_turn>user\nName the capital of Japan. Answer with one "
        "word.<end_of_turn>\n<start_of_turn>model\n",
        config);
    EXPECT_FALSE(result.text.empty());
    EXPECT_NE(result.text.find("Tokyo"), std::string::npos)
        << "greedy Gemma2 output: " << result.text;
}

TEST(Phi3RealModelTest, LoadsAndGenerates)
{
    const char* model_path = std::getenv("NEXUS_TEST_PHI3_MODEL");
    if (model_path == nullptr || *model_path == '\0') {
        GTEST_SKIP() << "set NEXUS_TEST_PHI3_MODEL to a Phi-3 GGUF to run";
    }
    EngineOptions options;
    options.backend = BackendPreference::cpu;
    options.context_length = 2048;
    auto engine = Engine::load(model_path, options);
    ASSERT_NE(engine, nullptr);
    EXPECT_EQ(engine->info().architecture, "phi3");
    GenerationConfig config;
    config.max_new_tokens = 16;
    config.sampling.temperature = 0.0F;
    const GenerationResult result = engine->generate(
        "<|system|>\nYou are a helpful assistant.<|end|>\n<|user|>\nName "
        "the capital of Japan. Answer with one word.<|end|>\n"
        "<|assistant|>\n",
        config);
    EXPECT_FALSE(result.text.empty());
    EXPECT_NE(result.text.find("Tokyo"), std::string::npos)
        << "greedy Phi-3 output: " << result.text;
}
