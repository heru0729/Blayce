#include "hub_settings.h"
#include "model_store.h"

#include <gtest/gtest.h>

#include <windows.h>

#include <cstdlib>
#include <filesystem>
#include <string>

namespace fs = std::filesystem;
using namespace nexus::hub;

namespace {

fs::path unique_temp_directory(const wchar_t* name)
{
    const fs::path directory =
        fs::temp_directory_path() /
        (std::wstring(name) + std::to_wstring(GetCurrentProcessId()));
    std::error_code ec;
    fs::remove_all(directory, ec);
    fs::create_directories(directory, ec);
    return directory;
}

fs::path test_model()
{
    const char* value = std::getenv("NEXUS_TEST_MODEL");
    return value == nullptr ? fs::path{} : fs::path(value);
}

} // namespace

TEST(HubSettingsTest, RoundTripPreservesValues)
{
    const fs::path directory = unique_temp_directory(L"nexus-hub-settings-");
    const fs::path file = directory / "settings.ini";
    Settings original;
    original.models_directory = directory / "models";
    original.download_directory = directory / "downloads";
    original.last_model = original.models_directory / "model.gguf";
    original.default_backend = nexus::runtime::BackendPreference::vulkan;
    original.threads = 6;
    original.context_length = 1024;
    original.dark_theme = false;
    original.language = "ja";
    original.first_run_complete = true;
    original.tools_enabled = true;
    original.allow_clock_tool = true;
    original.allow_echo_tool = true;
    original.allow_system_tool = false;
    original.tool_max_rounds = 4;
    original.tool_timeout_seconds = 7;

    std::string error;
    ASSERT_TRUE(save_settings_to(file, original, error)) << error;
    const Settings loaded = load_settings_from(file);
    EXPECT_EQ(loaded.models_directory, original.models_directory);
    EXPECT_EQ(loaded.download_directory, original.download_directory);
    EXPECT_EQ(loaded.last_model, original.last_model);
    EXPECT_EQ(loaded.default_backend, original.default_backend);
    EXPECT_EQ(loaded.threads, 6);
    EXPECT_EQ(loaded.context_length, 1024);
    EXPECT_FALSE(loaded.dark_theme);
    EXPECT_EQ(loaded.language, "ja");
    EXPECT_TRUE(loaded.first_run_complete);
    EXPECT_TRUE(loaded.tools_enabled);
    EXPECT_TRUE(loaded.allow_clock_tool);
    EXPECT_TRUE(loaded.allow_echo_tool);
    EXPECT_FALSE(loaded.allow_system_tool);
    EXPECT_EQ(loaded.tool_max_rounds, 4);
    EXPECT_EQ(loaded.tool_timeout_seconds, 7);

    std::error_code ec;
    fs::remove_all(directory, ec);
}

TEST(HubSettingsTest, MissingFileUsesDefaults)
{
    const fs::path directory = unique_temp_directory(L"nexus-hub-missing-");
    const Settings settings = load_settings_from(directory / "missing.ini");
    EXPECT_FALSE(settings.models_directory.empty());
    EXPECT_FALSE(settings.download_directory.empty());
    EXPECT_FALSE(settings.first_run_complete);
    std::error_code ec;
    fs::remove_all(directory, ec);
}

TEST(HubSettingsTest, UnicodeDataDirectoryEnvironment)
{
    const fs::path directory = unique_temp_directory(L"nexus-hub-データ-");
    wchar_t previous[32768]{};
    const DWORD previous_length =
        GetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR", previous, 32768);
    ASSERT_NE(SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR",
                                      directory.wstring().c_str()),
              0);
    EXPECT_EQ(app_data_directory(), directory);
    if (previous_length == 0) {
        SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR", nullptr);
    } else {
        SetEnvironmentVariableW(L"NEXUS_HUB_DATA_DIR", previous);
    }
    std::error_code ec;
    fs::remove_all(directory, ec);
}

TEST(HubModelStoreTest, InspectsRealModel)
{
    const fs::path model = test_model();
    if (model.empty() || !fs::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    std::string error;
    const auto entry = inspect_model(model, error);
    ASSERT_TRUE(entry.has_value()) << error;
    EXPECT_EQ(entry->architecture, "llama");
    EXPECT_GT(entry->file_size, 0U);
    EXPECT_FALSE(entry->quantization.empty());
    EXPECT_TRUE(entry->inference_ready);
}

TEST(HubModelStoreTest, ImportsScansAndRemoves)
{    const fs::path source = test_model();
    if (source.empty() || !fs::exists(source)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    const fs::path directory = unique_temp_directory(L"nexus-hub-models-");
    fs::path destination;
    std::string error;
    ASSERT_TRUE(import_model(source, directory, destination, error)) << error;
    EXPECT_TRUE(fs::exists(destination));

    const auto models = scan_models(directory);
    ASSERT_EQ(models.size(), 1U);
    EXPECT_EQ(models.front().path, destination);
    EXPECT_TRUE(models.front().inference_ready);

    ASSERT_TRUE(remove_model(destination, error)) << error;
    EXPECT_FALSE(fs::exists(destination));
    std::error_code ec;
    fs::remove_all(directory, ec);
}

TEST(HubModelStoreTest, FiltersByModelMetadata)
{
    ModelEntry model;
    model.name = "Qwen2.5-7B-Instruct-Q4_K_M.gguf";
    model.architecture = "qwen2";
    model.quantization = "Q4_K_M";
    model.reason = "structurally ready";

    EXPECT_TRUE(model_matches_query(model, ""));
    EXPECT_TRUE(model_matches_query(model, "qwen"));
    EXPECT_TRUE(model_matches_query(model, "QWEN2"));
    EXPECT_TRUE(model_matches_query(model, "instruct"));
    EXPECT_TRUE(model_matches_query(model, "q4_k"));
    EXPECT_TRUE(model_matches_query(model, "structurally"));
    EXPECT_FALSE(model_matches_query(model, "mistral"));
    EXPECT_FALSE(model_matches_query(model, "llama"));

    ModelEntry japanese;
    japanese.name = "日本語テスト.gguf";
    japanese.architecture = "llama";
    EXPECT_TRUE(model_matches_query(japanese, "日本語"));
    EXPECT_TRUE(model_matches_query(japanese, "LLAMA"));
    EXPECT_FALSE(model_matches_query(japanese, "英語"));
}
