#include "nexus/shared/preferences.h"
#include "nexus/shared/model_catalog.h"
#include "nexus/shared/context.h"
#include "nexus/shared/hardware.h"

#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>

using namespace nexus::shared;

namespace {

class TemporaryFile {
public:
    explicit TemporaryFile(const char* name)
    {
        const auto stamp = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
        directory_ = std::filesystem::temp_directory_path() /
                     ("nexus-shared-test-" + std::to_string(stamp));
        std::filesystem::create_directories(directory_);
        path_ = directory_ / name;
    }

    ~TemporaryFile()
    {
        std::error_code error;
        std::filesystem::remove_all(directory_, error);
    }

    const std::filesystem::path& path() const noexcept { return path_; }

private:
    std::filesystem::path directory_;
    std::filesystem::path path_;
};

} // namespace

TEST(SharedPreferencesTest, LanguageCodesRoundTrip)
{
    for (const auto& choice : response_languages()) {
        EXPECT_EQ(from_code(to_code(choice.value)), choice.value);
        EXPECT_FALSE(choice.code.empty());
        EXPECT_FALSE(choice.label.empty());
    }
    EXPECT_EQ(from_code("unknown"), ResponseLanguage::automatic);
}

TEST(SharedPreferencesTest, SavesAndLoadsSharedLanguage)
{
    TemporaryFile file("preferences.ini");
    {
        std::ofstream output(file.path());
        output << "# user comment\n"
               << "future_key=keep-me\n";
    }
    std::string error;
    Preferences preferences;
    preferences.response_language = ResponseLanguage::japanese;
    ASSERT_TRUE(save_preferences_to(file.path(), preferences, error))
        << error;
    const Preferences loaded = load_preferences_from(file.path());
    EXPECT_EQ(loaded.response_language, ResponseLanguage::japanese);

    std::ifstream input(file.path());
    const std::string content((std::istreambuf_iterator<char>(input)),
                              std::istreambuf_iterator<char>());
    EXPECT_NE(content.find("response_language=ja"), std::string::npos);
    EXPECT_NE(content.find("future_key=keep-me"), std::string::npos);
}

TEST(SharedPreferencesTest, LastModelRoundTripsAndSurvivesLanguageSave)
{
    TemporaryFile file("preferences.ini");
    {
        std::ofstream output(file.path());
        output << "# user comment\n"
               << "future_key=keep-me\n"
               << "last_model=C:\\old\\model.gguf\n";
    }
    std::string error;
    // A caller that only changes the language must not erase last_model.
    Preferences preferences = load_preferences_from(file.path());
    EXPECT_EQ(preferences.last_model, "C:\\old\\model.gguf");
    preferences.response_language = ResponseLanguage::english;
    ASSERT_TRUE(save_preferences_to(file.path(), preferences, error))
        << error;
    EXPECT_EQ(load_preferences_from(file.path()).last_model,
              "C:\\old\\model.gguf");

    // Recording a new model replaces the old line and keeps other lines.
    preferences.last_model = "C:\\Users\\you\\My Models\\qwen.gguf";
    ASSERT_TRUE(save_preferences_to(file.path(), preferences, error))
        << error;
    const Preferences loaded = load_preferences_from(file.path());
    EXPECT_EQ(loaded.last_model, "C:\\Users\\you\\My Models\\qwen.gguf");
    EXPECT_EQ(loaded.response_language, ResponseLanguage::english);
    std::ifstream input(file.path());
    const std::string content((std::istreambuf_iterator<char>(input)),
                              std::istreambuf_iterator<char>());
    EXPECT_NE(content.find("# user comment"), std::string::npos);
    EXPECT_NE(content.find("future_key=keep-me"), std::string::npos);
    EXPECT_EQ(content.find("C:\\old\\model.gguf"), std::string::npos);
}

TEST(SharedPreferencesTest, DetectsOnlyInstructionShapedRequests)
{
    EXPECT_EQ(detect_explicit_language("Please answer in English."),
              ResponseLanguage::english);
    EXPECT_EQ(detect_explicit_language("日本語で答えてください"),
              ResponseLanguage::japanese);
    EXPECT_EQ(detect_explicit_language("한국어로 답해 주세요"),
              ResponseLanguage::korean);
    EXPECT_EQ(detect_explicit_language("用中文回答"),
              ResponseLanguage::chinese);
    EXPECT_EQ(detect_explicit_language("Réponds en français, merci"),
              ResponseLanguage::french);
    EXPECT_EQ(detect_explicit_language("Antworte auf Deutsch"),
              ResponseLanguage::german);
    EXPECT_EQ(detect_explicit_language("Responde en español"),
              ResponseLanguage::spanish);

    EXPECT_EQ(detect_explicit_language("I am learning English grammar."),
              ResponseLanguage::automatic);
    EXPECT_EQ(detect_explicit_language("What is the capital of France?"),
              ResponseLanguage::automatic);
}

TEST(SharedPreferencesTest, ResolvePriority)
{
    EXPECT_EQ(resolve_response_language(ResponseLanguage::japanese,
                                        ResponseLanguage::automatic,
                                        "Answer in English."),
              ResponseLanguage::english);
    EXPECT_EQ(resolve_response_language(ResponseLanguage::english,
                                        ResponseLanguage::japanese,
                                        "What is this?"),
              ResponseLanguage::japanese);
    EXPECT_EQ(resolve_response_language(ResponseLanguage::german,
                                        ResponseLanguage::automatic,
                                        "What is this?"),
              ResponseLanguage::german);
    EXPECT_EQ(resolve_response_language(ResponseLanguage::automatic,
                                        ResponseLanguage::automatic,
                                        "What is this?"),
              ResponseLanguage::automatic);
}

TEST(SharedPreferencesTest, AppliesInstructionWithoutDestroyingSystemPrompt)
{
    const std::string with_system =
        apply_language_instruction("You are a careful assistant.",
                                   ResponseLanguage::japanese);
    EXPECT_NE(with_system.find("You are a careful assistant."),
              std::string::npos);
    EXPECT_NE(with_system.find("Japanese"), std::string::npos);

    const std::string only_instruction =
        apply_language_instruction("", ResponseLanguage::english);
    EXPECT_EQ(only_instruction, "Answer in English.");
}

TEST(SharedPreferencesTest, FormatsMeasuredContextAndWarnsNearLimit)
{
    EXPECT_EQ(format_count(0), "0");
    EXPECT_EQ(format_count(1024), "1,024");
    EXPECT_EQ(format_count(1234567), "1,234,567");
    EXPECT_EQ(format_count(32768), "32,768");
    EXPECT_EQ(format_count(131072), "131,072");
    EXPECT_EQ(format_count(2048), "2,048");

    EXPECT_EQ(format_context_compact(1024, 4096),
              "Context: 1,024/4,096 (25%)");
    EXPECT_EQ(format_context_meter(1024, 4096),
              "Context 1,024 / 4,096 tokens (25%) | 3,072 left");
    EXPECT_EQ(format_context_compact(0, 0), "Context: N/A");
    EXPECT_EQ(format_context_compact(112, 32768),
              "Context: 112/32,768 (0%)");
    EXPECT_EQ(format_context_meter(0, 0), "Context N/A");
    EXPECT_FALSE(context_near_limit(3686, 4096));
    EXPECT_TRUE(context_near_limit(3687, 4096));
    EXPECT_NE(format_context_meter(4000, 4096).find("near limit"),
              std::string::npos);
}

TEST(SharedCatalogTest, EntriesCarryVerifiedMetadata)
{
    const auto& catalog = builtin_catalog();
    ASSERT_FALSE(catalog.empty());
    for (const auto& model : catalog) {
        EXPECT_FALSE(model.id.empty());
        EXPECT_FALSE(model.name.empty());
        EXPECT_FALSE(model.family.empty());
        EXPECT_FALSE(model.license.empty());
        EXPECT_FALSE(model.source_url.empty());
        EXPECT_NE(model.source_url.rfind("https://", 0), std::string::npos);
        EXPECT_GT(model.file_size_bytes, 0U);
        EXPECT_GT(model.context_length, 0U);
        EXPECT_FALSE(model.runtime_status.empty());
        EXPECT_TRUE(model.runtime_status.find("not implemented") !=
                        std::string::npos ||
                    model.runtime_status.find("not run") !=
                        std::string::npos)
            << model.id;
    }
}

TEST(SharedCatalogTest, RuntimeSupportFlagMatchesStatus)
{
    const auto& catalog = builtin_catalog();
    const auto find_id = [&](std::string_view id) -> const CatalogModel& {
        for (const auto& model : catalog) {
            if (model.id == id) {
                return model;
            }
        }
        throw std::runtime_error("missing catalog id");
    };
    EXPECT_TRUE(find_id("qwen2.5-1.5b-instruct-q4km").runtime_supported);
    EXPECT_TRUE(find_id("qwen2.5-7b-instruct-q4km").runtime_supported);
    EXPECT_FALSE(find_id("gemma-2-9b-it-q4km").runtime_supported);
    EXPECT_FALSE(find_id("phi-3.5-mini-instruct-q4km").runtime_supported);
    for (const auto& model : catalog) {
        if (model.runtime_supported) {
            EXPECT_EQ(model.runtime_status.find("not implemented"),
                      std::string::npos)
                << model.id;
        } else {
            EXPECT_NE(model.runtime_status.find("not implemented"),
                      std::string::npos)
                << model.id;
        }
    }
}

TEST(SharedCatalogTest, SearchMatchesFamilyLicenseAndQuantization)
{
    const auto qwen = search_catalog("qwen");
    EXPECT_GE(qwen.size(), 2U);
    for (const auto* model : qwen) {
        EXPECT_NE(model->family, "Mistral");
    }
    const auto mit = search_catalog("MIT");
    EXPECT_GE(mit.size(), 2U);
    EXPECT_TRUE(search_catalog("definitely-not-a-model").empty());
    EXPECT_EQ(search_catalog("").size(), builtin_catalog().size());
}

TEST(SharedCatalogTest, LocalMatchingIsExplicitlyPossibleOnly)
{
    const auto& catalog = builtin_catalog();
    ASSERT_FALSE(catalog.empty());
    EXPECT_TRUE(catalog_matches_local_name(catalog.front(), "my-mistral.gguf"));
    EXPECT_FALSE(catalog_matches_local_name(catalog.front(), "stories260K.gguf"));
}

TEST(SharedCatalogTest, FitEstimateUsesRamPlusVram)
{
    CatalogModel model;
    model.file_size_bytes = 4ULL * 1024ULL * 1024ULL * 1024ULL;
    constexpr std::uint64_t giB = 1024ULL * 1024ULL * 1024ULL;
    EXPECT_EQ(estimate_fit(model, 6 * giB, 0), CatalogFit::fits_ram);
    EXPECT_EQ(estimate_fit(model, 3 * giB, 3 * giB),
              CatalogFit::offload_or_gpu);
    EXPECT_EQ(estimate_fit(model, 2 * giB, 1 * giB),
              CatalogFit::too_large);
    EXPECT_EQ(estimate_fit(model, 0, 0), CatalogFit::unknown);
    EXPECT_NE(to_string(CatalogFit::fits_ram).find("estimated"),
              std::string::npos);
}

TEST(SharedContextTest, ReportsPolicyThresholds)
{
    const auto counter = [](std::string_view text) {
        std::istringstream stream{std::string(text)};
        std::string word;
        std::uint32_t count = 0;
        while (stream >> word) {
            ++count;
        }
        return count;
    };
    std::vector<ContextMessage> history;
    history.push_back({"user", "one two three four five six seven"});
    const auto plan = plan_context("system", {}, history, 100, counter);
    EXPECT_EQ(plan.action, ContextAction::none);
    EXPECT_LE(plan.planned_tokens, plan.original_tokens);
    EXPECT_TRUE(context_fits_without_warning(10, 100));
    EXPECT_FALSE(context_fits_without_warning(90, 100));
    EXPECT_FALSE(context_fits_without_warning(10, 0));
}

TEST(SharedContextTest, CompressesWithoutDeletingImportantConstraints)
{
    const auto counter = [](std::string_view text) {
        std::istringstream stream{std::string(text)};
        std::string word;
        std::uint32_t count = 0;
        while (stream >> word) {
            ++count;
        }
        return count;
    };
    std::vector<ContextMessage> history;
    history.push_back({"user", "must preserve this constraint alpha beta"});
    for (int index = 0; index < 20; ++index) {
        history.push_back({"assistant",
                           "ordinary reply " + std::to_string(index) +
                               " with several words"});
        history.push_back({"user", "ordinary question " + std::to_string(index)});
    }
    history.push_back({"user", "current question delta"});
    const auto original = history;
    const auto plan = plan_context("system prompt", {}, history, 120, counter);

    EXPECT_EQ(plan.action, ContextAction::rebuild);
    EXPECT_GT(plan.removed_messages, 0U);
    EXPECT_TRUE(plan.used_extractive_summary);
    EXPECT_FALSE(plan.summary.empty());
    EXPECT_NE(plan.summary.find("must preserve this"), std::string::npos);
    EXPECT_EQ(plan.messages.back().text, "current question delta");
    EXPECT_LE(plan.planned_tokens, 120U);
    EXPECT_LT(plan.planned_tokens, plan.original_tokens);
    EXPECT_EQ(history, original);
}

TEST(SharedContextTest, WarningAndPrepareDoNotCompress)
{
    const auto counter = [](std::string_view text) {
        return static_cast<std::uint32_t>(text.size() / 4 + 1);
    };
    std::vector<ContextMessage> history(10, {"user", "0123456789abcdef"});
    const auto baseline =
        plan_context("system", {}, history, 10000, counter);
    const auto warning = plan_context(
        "system", {}, history,
        static_cast<std::uint32_t>(
            static_cast<double>(baseline.original_tokens) / 0.65) + 1,
        counter);
    EXPECT_EQ(warning.action, ContextAction::warning);
    EXPECT_EQ(warning.removed_messages, 0U);

    const auto prepare = plan_context(
        "system", {}, history,
        static_cast<std::uint32_t>(
            static_cast<double>(baseline.original_tokens) / 0.80) + 1,
        counter);
    EXPECT_EQ(prepare.action, ContextAction::prepare);
    EXPECT_EQ(prepare.removed_messages, 0U);
}

TEST(SharedContextTest, UnknownMaximumKeepsEverything)
{
    const auto counter = [](std::string_view text) {
        return static_cast<std::uint32_t>(text.size());
    };
    std::vector<ContextMessage> history{{"user", "hello"}};
    const auto plan = plan_context("system", {}, history, 0, counter);
    EXPECT_EQ(plan.action, ContextAction::none);
    EXPECT_EQ(plan.messages.size(), 1U);
    EXPECT_EQ(plan.original_tokens, 0U);
}

TEST(SharedContextTest, ReservesGenerationAndCurrentMessageBudget)
{
    const auto counter = [](std::string_view text) {
        std::istringstream stream{std::string(text)};
        std::string word;
        std::uint32_t count = 0;
        while (stream >> word) {
            ++count;
        }
        return count;
    };
    std::vector<ContextMessage> history;
    for (int index = 0; index < 40; ++index) {
        history.push_back({"user", "question with several words " +
                                       std::to_string(index)});
        history.push_back({"assistant", "answer with several words " +
                                            std::to_string(index)});
    }
    const auto plan = plan_context("system prompt", {}, history, 256, counter,
                                   64);
    EXPECT_EQ(plan.budget_tokens, 192U);
    EXPECT_TRUE(plan.fits);
    EXPECT_LE(plan.planned_tokens, 192U);
    EXPECT_LE(plan.planned_tokens,
              static_cast<std::uint32_t>(192 * 0.80) + 1);
    EXPECT_EQ(plan.messages.back().text,
              history.back().text);
}

TEST(SharedContextTest, ProtectsSystemPromptAndReportsImpossibleFit)
{
    const auto counter = [](std::string_view text) {
        std::istringstream stream{std::string(text)};
        std::string word;
        std::uint32_t count = 0;
        while (stream >> word) {
            ++count;
        }
        return count;
    };
    const std::string system =
        "important system instruction that must be preserved";
    std::vector<ContextMessage> history{{"user", "hello"}};
    const auto plan = plan_context(system, {}, history, 8, counter, 2);
    EXPECT_FALSE(plan.fits);
    EXPECT_EQ(plan.action, ContextAction::rebuild);
    EXPECT_EQ(plan.system_prompt, system);
    EXPECT_FALSE(plan.used_extractive_summary);
}

TEST(SharedContextTest, RejectsLastMessageThatAloneExceedsBudget)
{
    const auto counter = [](std::string_view text) {
        std::istringstream stream{std::string(text)};
        std::string word;
        std::uint32_t count = 0;
        while (stream >> word) {
            ++count;
        }
        return count;
    };
    std::vector<ContextMessage> history{
        {"user", "this single message is deliberately far too large for the "
                 "configured context budget and cannot be compressed away"}};
    const auto plan = plan_context("", {}, history, 8, counter);
    EXPECT_FALSE(plan.fits);
    EXPECT_EQ(plan.messages.size(), 1U);
    EXPECT_EQ(plan.messages.front().text, history.front().text);
}

TEST(SharedContextTest, ConfigurableTargetRatioLeavesHeadroom)
{
    const auto counter = [](std::string_view text) {
        std::istringstream stream{std::string(text)};
        std::string word;
        std::uint32_t count = 0;
        while (stream >> word) {
            ++count;
        }
        return count;
    };
    std::vector<ContextMessage> history;
    for (int index = 0; index < 60; ++index) {
        history.push_back({"assistant",
                           "reply text with a number " + std::to_string(index)});
        history.push_back({"user",
                           "question text with a number " +
                               std::to_string(index)});
    }
    ContextPolicy policy;
    policy.target_ratio = 0.50;
    const auto plan =
        plan_context("system", {}, history, 512, counter, 0, policy);
    EXPECT_LE(plan.planned_tokens,
              static_cast<std::uint32_t>(512 * 0.50) + 1);
    EXPECT_TRUE(plan.fits);
}

TEST(SharedContextTest, ValidatesBudgetsFrom256To4096)
{
    const auto counter = [](std::string_view text) {
        std::istringstream stream{std::string(text)};
        std::string word;
        std::uint32_t count = 0;
        while (stream >> word) {
            ++count;
        }
        return count;
    };
    for (const std::uint32_t budget :
         {256U, 512U, 1024U, 2048U, 4096U}) {
        std::vector<ContextMessage> history;
        std::uint32_t estimated = 0;
        int index = 0;
        while (estimated < budget * 3) {
            ContextMessage user{
                "user",
                "important constraint must remain visible " +
                    std::to_string(index)};
            ContextMessage assistant{
                "assistant",
                "decision and next step with several words " +
                    std::to_string(index)};
            estimated += counter(user.text) + 4;
            estimated += counter(assistant.text) + 4;
            history.push_back(std::move(user));
            history.push_back(std::move(assistant));
            ++index;
        }
        const auto plan = plan_context(
            "system instruction", {}, history, budget, counter, budget / 8);
        EXPECT_TRUE(plan.fits) << "budget=" << budget;
        EXPECT_LE(plan.planned_tokens, budget - budget / 8)
            << "budget=" << budget;
        EXPECT_NE(plan.action, ContextAction::none) << "budget=" << budget;
        EXPECT_GT(plan.removed_messages, 0U) << "budget=" << budget;
        EXPECT_FALSE(plan.summary.empty()) << "budget=" << budget;
        EXPECT_EQ(plan.messages.back().text, history.back().text)
            << "budget=" << budget;
    }
}

TEST(SharedHardwareTest, AutoPlanPreservesMemoryAndPrefersVulkan)
{
    HardwareProfile hardware;
    hardware.logical_cores = 8;
    hardware.ram_bytes = 32ULL * 1024 * 1024 * 1024;
    hardware.vram_bytes = 8ULL * 1024 * 1024 * 1024;
    ModelFootprint model;
    model.weights_bytes = 4ULL * 1024 * 1024 * 1024;
    model.kv_bytes_per_token = 256ULL * 1024;
    model.context_length = 32768;
    model.layer_count = 32;

    const auto plan = plan_hardware(hardware, model);
    EXPECT_EQ(plan.threads, 7U);
    EXPECT_FALSE(plan.threads_manual);
    EXPECT_EQ(plan.backend, "vulkan");
    EXPECT_GT(plan.gpu_layers, 0U);
    EXPECT_LE(plan.gpu_layers, model.layer_count);
    EXPECT_LE(plan.context_length, model.context_length);
    EXPECT_TRUE(plan.fits);
    EXPECT_GT(plan.estimated_ram_bytes, 0U);
    EXPECT_GT(plan.estimated_vram_bytes, 0U);
}

TEST(SharedHardwareTest, ManualValuesAreNeverReplaced)
{
    HardwareProfile hardware;
    hardware.logical_cores = 16;
    hardware.ram_bytes = 64ULL * 1024 * 1024 * 1024;
    hardware.vram_bytes = 0;
    ModelFootprint model;
    model.weights_bytes = 2ULL * 1024 * 1024 * 1024;
    model.kv_bytes_per_token = 1024;
    model.context_length = 8192;
    model.layer_count = 24;

    const auto plan = plan_hardware(hardware, model, 3, 4096, "cpu", 0);
    EXPECT_EQ(plan.threads, 3U);
    EXPECT_TRUE(plan.threads_manual);
    EXPECT_EQ(plan.context_length, 4096U);
    EXPECT_TRUE(plan.context_manual);
    EXPECT_EQ(plan.backend, "cpu");
    EXPECT_TRUE(plan.backend_manual);
    EXPECT_EQ(plan.gpu_layers, 0U);
}

TEST(SharedHardwareTest, ReportsWhenTheModelCannotFit)
{
    HardwareProfile hardware;
    hardware.logical_cores = 4;
    hardware.ram_bytes = 2ULL * 1024 * 1024 * 1024;
    hardware.vram_bytes = 0;
    ModelFootprint model;
    model.weights_bytes = 8ULL * 1024 * 1024 * 1024;
    model.kv_bytes_per_token = 1024;
    model.context_length = 4096;
    model.layer_count = 32;

    const auto plan = plan_hardware(hardware, model);
    EXPECT_FALSE(plan.fits);
    EXPECT_EQ(plan.backend, "cpu");
    EXPECT_FALSE(plan.notes.empty());
}


TEST(SharedCatalogTest, DownloadableEntriesCarryVerifiedFiles)
{
    const auto& catalog = builtin_catalog();
    std::size_t downloadable = 0;
    for (const auto& model : catalog) {
        if (model.download_url.empty()) {
            continue;
        }
        ++downloadable;
        EXPECT_EQ(model.download_url.rfind("https://", 0), 0U);
        EXPECT_NE(model.download_url.find("/resolve/main/"),
                  std::string::npos);
        EXPECT_NE(model.file_name.rfind(".gguf"), std::string::npos);
        EXPECT_EQ(model.sha256.size(), 64U);
        for (const char character : model.sha256) {
            EXPECT_TRUE(std::isxdigit(static_cast<unsigned char>(character)))
                << model.id;
        }
    }
    // Every catalog entry is downloadable through the catalog API.
    EXPECT_EQ(downloadable, catalog.size());
    EXPECT_EQ(catalog.size(), 10U);
    const auto find_id = [&](std::string_view id) -> const CatalogModel& {
        for (const auto& model : catalog) {
            if (model.id == id) {
                return model;
            }
        }
        throw std::runtime_error("missing catalog id");
    };
    EXPECT_EQ(find_id("qwen2.5-1.5b-instruct-q4km").sha256,
              "6a1a2eb6d15622bf3c96857206351ba97e1af16c30d7a74ee38970e434e9407e");
    EXPECT_EQ(find_id("qwen2.5-0.5b-instruct-q4km").sha256,
              "74a4da8c9fdbcd15bd1f6d01d621410d31c6fc00986f5eb687824e7b93d7a9db");
    EXPECT_EQ(find_id("tinyllama-1.1b-chat-v1.0-q4km").sha256,
              "9fecc3b3cd76bba89d504f29b616eedf7da85b96540e490ca5824d3f7d2776a0");
    EXPECT_EQ(find_id("qwen2.5-7b-instruct-q4km").sha256,
              "65b8fcd92af6b4fefa935c625d1ac27ea29dcb6ee14589c55a8f115ceaaa1423");
}
