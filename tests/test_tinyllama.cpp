#include "nexus/runtime/engine.h"
#include "nexus/runtime/error.h"

#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>
#include <string>

using namespace nexus::runtime;
namespace fs = std::filesystem;

TEST(TinyLlamaQuantizedTest, ApacheLicensedModelMatchesReferenceCompletion)
{
    const char* directory_env = std::getenv("NEXUS_TEST_TINYLLAMA_DIR");
    if (directory_env == nullptr || *directory_env == '\0') {
        GTEST_SKIP() << "set NEXUS_TEST_TINYLLAMA_DIR for TinyLlama checks";
    }
    const fs::path directory = directory_env;

    struct Case {
        const char* file;
        const char* expected;
        const char* format_token;
    };
    const Case cases[] = {
        {"tinyllama-1.1b-chat-v1.0.Q4_0.output-q8.gguf",
         ", there was a young girl named Lily. Lily was a kind and gentle girl who loved",
         "q4_0"},
        {"tinyllama-1.1b-chat-v1.0.Q5_0.output-q8.gguf",
         ", there was a young girl named Lily. She lived in a small village, surrounded by fields",
         "q5_0"},
        {"tinyllama-1.1b-chat-v1.0.Q4_K_M.gguf",
         ", there was a young girl named Lily. Lily was a kind and gentle girl who loved",
         "q4_k"},
        {"tinyllama-1.1b-chat-v1.0.Q5_K_M.gguf",
         ", there was a young girl named Lily. Lily was a kind and gentle girl, always",
         "q5_k"},
        {"tinyllama-1.1b-chat-v1.0.Q6_K.gguf",
         ", there was a young girl named Lily. Lily was a kind and gentle girl who loved",
         "q6_k"},
    };

    EngineOptions options;
    options.threads = 8;
    options.backend = BackendPreference::cpu;

    for (const auto& test : cases) {
        SCOPED_TRACE(test.file);
        const fs::path path = directory / test.file;
        ASSERT_TRUE(fs::exists(path)) << "missing model: " << path;

        auto engine = Engine::load(path, options);
        EXPECT_EQ(engine->info().architecture, "llama");
        EXPECT_NE(engine->info().storage_summary.find("f32"), std::string::npos);
        EXPECT_NE(engine->info().storage_summary.find(test.format_token),
                  std::string::npos);
        EXPECT_GT(engine->info().weight_bytes, 0U);
        EXPECT_GT(engine->info().kv_cache_bytes, 0U);

        GenerationConfig config;
        config.max_new_tokens = 20;
        config.sampling.temperature = 0.0F;
        config.sampling.top_k = 0;
        config.sampling.top_p = 1.0F;
        config.sampling.repetition_penalty = 1.0F;
        config.sampling.repetition_last_n = 0;

        const auto result = engine->generate("Once upon a time", config);
        EXPECT_EQ(result.text, test.expected);
        EXPECT_EQ(result.stats.prompt_tokens, 5U);
        EXPECT_EQ(result.stats.generated_tokens, 20U);
        EXPECT_GT(result.stats.ttft_ms, 0.0);
        EXPECT_GT(result.stats.generation_tokens_per_second, 0.0);

        const auto second = engine->generate("Once upon a time", config);
        EXPECT_EQ(second.text, result.text);
    }
}
