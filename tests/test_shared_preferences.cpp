#include "nexus/shared/preferences.h"
#include "nexus/shared/model_catalog.h"
#include "nexus/shared/context.h"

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

    EXPECT_EQ(format_context_compact(1024, 4096),
              "Context: 1,024/4,096 (25%)");
    EXPECT_EQ(format_context_meter(1024, 4096),
              "Context 1,024 / 4,096 tokens (25%) | 3,072 left");
    EXPECT_EQ(format_context_compact(0, 0), "Context: N/A");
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
