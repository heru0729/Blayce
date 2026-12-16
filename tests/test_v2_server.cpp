// v2 server features: server settings in preferences.ini, usage
// statistics persistence, backups, and the widened tool-call formats.
#include "backup_manager.hpp"
#include "server_settings.hpp"
#include "tool_calling.hpp"
#include "usage_stats.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>

namespace {

namespace fs = std::filesystem;
using namespace nexus::server;

fs::path make_temp_dir(const std::string& name)
{
    const fs::path directory = fs::temp_directory_path() / name;
    fs::remove_all(directory);
    fs::create_directories(directory);
    return directory;
}

std::string read_file(const fs::path& path)
{
    std::ifstream input(path, std::ios::binary);
    std::ostringstream buffer;
    buffer << input.rdbuf();
    return buffer.str();
}

} // namespace

TEST(ServerSettingsTest, DefaultsAreSafe)
{
    const fs::path directory = make_temp_dir("nexus-v2-settings-default");
    const ServerSettings settings =
        load_server_settings(directory / "preferences.ini");
    EXPECT_FALSE(settings.lan_enabled);
    EXPECT_TRUE(settings.lan_api_key.empty());
    EXPECT_DOUBLE_EQ(settings.backup_interval_hours, 24.0);
    EXPECT_TRUE(settings.mcp_enabled);
    EXPECT_FALSE(settings.mcp_allow_chat);
}

TEST(ServerSettingsTest, RoundTripPreservesUnrelatedLines)
{
    const fs::path directory = make_temp_dir("nexus-v2-settings-roundtrip");
    const fs::path file = directory / "preferences.ini";
    {
        std::ofstream output(file);
        output << "# NEXUS shared preferences v1\n"
               << "response_language=ja\n"
               << "last_model=C:\\models\\qwen.gguf\n"
               << "unknown_key=keepme\n";
    }
    ServerSettings settings;
    settings.lan_enabled = true;
    settings.lan_api_key = generate_api_key();
    settings.backup_interval_hours = 6.5;
    settings.mcp_enabled = false;
    settings.mcp_allow_chat = true;
    std::string error;
    ASSERT_TRUE(save_server_settings(file, settings, error)) << error;

    const ServerSettings loaded = load_server_settings(file);
    EXPECT_TRUE(loaded.lan_enabled);
    EXPECT_EQ(loaded.lan_api_key, settings.lan_api_key);
    EXPECT_DOUBLE_EQ(loaded.backup_interval_hours, 6.5);
    EXPECT_FALSE(loaded.mcp_enabled);
    EXPECT_TRUE(loaded.mcp_allow_chat);

    const std::string text = read_file(file);
    EXPECT_NE(text.find("response_language=ja"), std::string::npos);
    EXPECT_NE(text.find("last_model="), std::string::npos);
    EXPECT_NE(text.find("unknown_key=keepme"), std::string::npos);
}

TEST(ServerSettingsTest, ModelContextRoundTripAndClear)
{
    const fs::path directory = make_temp_dir("nexus-v2-model-context");
    const fs::path file = directory / "preferences.ini";
    std::string error;
    ASSERT_TRUE(save_model_context(file, "My Model (Q4).gguf", 8192, error))
        << error;
    EXPECT_EQ(load_model_contexts(file)["My Model (Q4).gguf"], 8192U);
    ASSERT_TRUE(save_model_context(file, "My Model (Q4).gguf", 0, error))
        << error;
    EXPECT_TRUE(load_model_contexts(file).empty());
}

TEST(ServerSettingsTest, LoopbackDetection)
{
    EXPECT_TRUE(is_loopback_address(""));
    EXPECT_TRUE(is_loopback_address("127.0.0.1"));
    EXPECT_TRUE(is_loopback_address("127.5.0.9"));
    EXPECT_TRUE(is_loopback_address("::1"));
    EXPECT_FALSE(is_loopback_address("192.168.1.10"));
    EXPECT_FALSE(is_loopback_address("10.0.0.2"));
}

TEST(UsageStatsTest, PersistsAcrossInstances)
{
    const fs::path directory = make_temp_dir("nexus-v2-usage-stats");
    const fs::path file = directory / "usage-stats.json";
    {
        UsageStats stats(file);
        stats.record("a.gguf", 100, 50, 10, 2.5);
        stats.record("a.gguf", 10, 5, 0, 0.5);
        stats.record("b.gguf", 7, 3, 1, 1.0);
    }
    UsageStats reloaded(file);
    const JsonValue json = reloaded.to_json();
    EXPECT_EQ(json.find("total_prompt_tokens")->number, 117);
    EXPECT_EQ(json.find("total_completion_tokens")->number, 58);
    EXPECT_EQ(json.find("total_reasoning_tokens")->number, 11);
    EXPECT_EQ(json.find("total_requests")->number, 3);
    ASSERT_EQ(json.find("models")->array.size(), 2U);
    EXPECT_FALSE(json.find("since")->string.empty());
}

TEST(BackupManagerTest, CreateListPruneKeepsUserData)
{
    const fs::path directory = make_temp_dir("nexus-v2-backup");
    fs::create_directories(directory / "conversations");
    {
        std::ofstream(directory / "preferences.ini")
            << "response_language=ja\n";
        std::ofstream(directory / "conversations" / "chat1.txt")
            << "You: hi\n";
        std::ofstream(directory / "conversations" / "ignore.md") << "x\n";
    }
    for (int index = 0; index < 3; ++index) {
        const BackupResult result =
            create_backup(directory, directory / "conversations", {}, 2);
        ASSERT_TRUE(result.ok) << result.error;
        EXPECT_GE(result.info.file_count, 2U);
        // Distinct generation names on fast runs.
        fs::rename(directory / "backups" / result.info.name,
                   directory / "backups" /
                       ("backup-2026010" + std::to_string(index + 1) +
                        "-000000"));
    }
    const std::vector<BackupInfo> backups = list_backups(directory);
    EXPECT_EQ(backups.size(), 2U);
    EXPECT_TRUE(fs::exists(directory / "conversations" / "chat1.txt"));
    EXPECT_TRUE(fs::exists(directory / "preferences.ini"));
}

TEST(ToolCallingV2Test, AcceptsQwenToolCallBlocksAndLegacyFields)
{
    std::string error;
    const JsonValue body = JsonValue::parse(
        R"({"tools":[{"type":"function","function":{"name":"clock",)"
        R"("parameters":{"type":"object","properties":{"zone":)"
        R"({"type":"string"}},"required":["zone"]}}}]})",
        error);
    ASSERT_TRUE(error.empty());
    ToolRequest request;
    ASSERT_TRUE(parse_tool_request(body, request, error)) << error;

    const ParsedToolResponse block = parse_tool_response(
        "Checking.\n<tool_call>\n{\"name\": \"clock\", \"arguments\": "
        "{\"zone\": \"UTC\"}}\n</tool_call>",
        request, "call-");
    ASSERT_TRUE(block.is_tool_call) << block.error;
    EXPECT_EQ(block.content, "Checking.");
    EXPECT_EQ(block.calls.at(0).name, "clock");

    const ParsedToolResponse bare = parse_tool_response(
        R"({"name":"clock","arguments":{"zone":"UTC"}})", request,
        "call-");
    EXPECT_TRUE(bare.is_tool_call) << bare.error;

    const JsonValue legacy = JsonValue::parse(
        R"({"functions":[{"name":"clock","parameters":{"type":"object",)"
        R"("properties":{}}}],"function_call":{"name":"clock"}})",
        error);
    ToolRequest legacy_request;
    ASSERT_TRUE(parse_tool_request(legacy, legacy_request, error)) << error;
    EXPECT_TRUE(legacy_request.enabled);
    EXPECT_EQ(legacy_request.selection.forced_name, "clock");
}
