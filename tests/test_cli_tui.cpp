#include "tui.h"

#include "nexus/runtime/chat_template.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#if defined(_WIN32)
#include <process.h>
#else
#include <unistd.h>
#endif

using namespace nexus::cli;

namespace {

std::filesystem::path test_directory()
{
#if defined(_WIN32)
    const int pid = _getpid();
#else
    const int pid = static_cast<int>(getpid());
#endif
    return std::filesystem::temp_directory_path() /
           ("nexus-cli-tui-test-" + std::to_string(pid));
}

} // namespace

TEST(CliTuiOptionsTest, ParsesSupportedOptions)
{
    TuiOptions options;
    std::string error;
    ASSERT_TRUE(parse_tui_options(
        {"--plain", "--no-color", "--model", "model.gguf", "--backend", "cpu",
         "--threads", "4", "--context", "2048", "--max-tokens", "32",
         "--width", "100", "--no-prefix-cache"},
        options, error))
        << error;
    EXPECT_TRUE(options.plain);
    EXPECT_TRUE(options.no_color);
    EXPECT_FALSE(options.prefix_cache);
    EXPECT_EQ(options.model, "model.gguf");
    EXPECT_EQ(options.backend, nexus::runtime::BackendPreference::cpu);
    EXPECT_EQ(options.threads, 4U);
    EXPECT_EQ(options.context_length, 2048U);
    EXPECT_EQ(options.max_new_tokens, 32U);
    EXPECT_EQ(options.width, 100);
}

TEST(CliTuiOptionsTest, RejectsUnknownOrInvalidOptions)
{
    TuiOptions options;
    std::string error;
    EXPECT_FALSE(parse_tui_options({"--backend", "metal"}, options, error));
    EXPECT_FALSE(error.empty());
    error.clear();
    EXPECT_FALSE(parse_tui_options({"--unknown"}, options, error));
    EXPECT_FALSE(error.empty());
    error.clear();
    EXPECT_FALSE(parse_tui_options({"--threads"}, options, error));
    EXPECT_FALSE(error.empty());
}

TEST(CliTuiCommandTest, ParsesCommandsAndArguments)
{
    EXPECT_EQ(parse_tui_command("/help").kind, TuiCommandKind::help);
    EXPECT_EQ(parse_tui_command("/exit").kind, TuiCommandKind::exit);
    EXPECT_EQ(parse_tui_command("/quit").kind, TuiCommandKind::exit);
    EXPECT_EQ(parse_tui_command("/models").kind, TuiCommandKind::unknown);
    EXPECT_EQ(parse_tui_command("/copy").kind, TuiCommandKind::copy);
    EXPECT_EQ(parse_tui_command("hello").kind, TuiCommandKind::none);

    const TuiCommand model = parse_tui_command("/model 2");
    EXPECT_EQ(model.kind, TuiCommandKind::model);
    ASSERT_EQ(model.arguments.size(), 1U);
    EXPECT_EQ(model.arguments[0], "2");

    const TuiCommand session =
        parse_tui_command("/session save \"my session\"");
    EXPECT_EQ(session.kind, TuiCommandKind::session);
    ASSERT_EQ(session.arguments.size(), 2U);
    EXPECT_EQ(session.arguments[0], "save");
    EXPECT_EQ(session.arguments[1], "my session");

    const TuiCommand unknown = parse_tui_command("/wat");
    EXPECT_EQ(unknown.kind, TuiCommandKind::unknown);
    EXPECT_FALSE(unknown.error.empty());

    const TuiCommand language = parse_tui_command("/lang ja");
    EXPECT_EQ(language.kind, TuiCommandKind::lang);
    ASSERT_EQ(language.arguments.size(), 1U);
    EXPECT_EQ(language.arguments[0], "ja");
    EXPECT_EQ(parse_tui_command("/language list").kind, TuiCommandKind::lang);

    const TuiCommand catalog = parse_tui_command("/catalog search qwen");
    EXPECT_EQ(catalog.kind, TuiCommandKind::catalog);
    ASSERT_EQ(catalog.arguments.size(), 2U);
    EXPECT_EQ(catalog.arguments[0], "search");
    EXPECT_EQ(catalog.arguments[1], "qwen");
}

TEST(CliTuiSessionTest, SavesLoadsListsRenamesAndRemoves)
{
    const auto directory = test_directory();
    std::error_code ec;
    std::filesystem::remove_all(directory, ec);
    TuiSessionStore store(directory);
    TuiSession session;
    session.name = "demo";
    session.messages = {
        {TuiMessage::Role::user, "こんにちは"},
        {TuiMessage::Role::assistant, "Hello\nwith a second line"},
    };
    std::string error;
    ASSERT_TRUE(store.save(session, "demo", error)) << error;
    ASSERT_TRUE(std::filesystem::exists(session.path));
    ASSERT_TRUE(std::filesystem::exists(
        store.conversations_directory() / "last-chat.txt"));

    TuiSession loaded;
    ASSERT_TRUE(store.load("demo", loaded, error)) << error;
    ASSERT_EQ(loaded.messages.size(), 2U);
    EXPECT_EQ(loaded.messages[0].text, "こんにちは");
    EXPECT_EQ(loaded.messages[1].text, "Hello\nwith a second line");

    const auto sessions = store.list(error);
    EXPECT_FALSE(sessions.empty());
    ASSERT_TRUE(store.rename(loaded, "renamed", error)) << error;
    EXPECT_TRUE(std::filesystem::exists(
        store.conversations_directory() / "renamed.txt"));
    ASSERT_TRUE(store.remove("renamed", error)) << error;
    EXPECT_FALSE(std::filesystem::exists(
        store.conversations_directory() / "renamed.txt"));
    std::filesystem::remove_all(directory, ec);
}

TEST(CliTuiSessionTest, PreservesRoleLikeLinesAndMarkdownHeadings)
{
    const auto directory = test_directory();
    std::error_code ec;
    std::filesystem::remove_all(directory, ec);
    TuiSessionStore store(directory);
    const std::string assistant_text =
        "NEXUS: this is content, not a new turn\n"
        "You: also content\n"
        "# heading\n"
        "\\literal backslash\n"
        "```cpp\n"
        "int x = 1;\n"
        "```";
    TuiSession session;
    session.messages = {
        {TuiMessage::Role::user, "show a transcript"},
        {TuiMessage::Role::assistant, assistant_text},
    };
    std::string error;
    ASSERT_TRUE(store.save(session, "escaped", error)) << error;

    TuiSession loaded;
    ASSERT_TRUE(store.load("escaped", loaded, error)) << error;
    ASSERT_EQ(loaded.messages.size(), 2U);
    EXPECT_EQ(loaded.messages[1].role, TuiMessage::Role::assistant);
    EXPECT_EQ(loaded.messages[1].text, assistant_text);
    std::filesystem::remove_all(directory, ec);
}

TEST(CliTuiSessionTest, SavingLastChatKeepsTheFile)
{
    const auto directory = test_directory();
    std::error_code ec;
    std::filesystem::remove_all(directory, ec);
    TuiSessionStore store(directory);
    TuiSession session;
    session.messages = {
        {TuiMessage::Role::user, "hello"},
        {TuiMessage::Role::assistant, "hi"},
    };
    std::string error;
    ASSERT_TRUE(store.save(session, "last-chat", error)) << error;
    const auto path = store.conversations_directory() / "last-chat.txt";
    EXPECT_TRUE(std::filesystem::exists(path));
    EXPECT_GT(std::filesystem::file_size(path, ec), 0U);
    std::filesystem::remove_all(directory, ec);
}

TEST(CliTuiSessionTest, HandlesCorruptOrUnknownText)
{
    const auto directory = test_directory();
    std::error_code ec;
    std::filesystem::remove_all(directory, ec);
    std::filesystem::create_directories(directory / "conversations");
    {
        std::ofstream output(directory / "conversations" / "corrupt.txt",
                             std::ios::binary);
        output << "random preamble\nYou: hi\ncontinuation\nNEXUS: ok\n";
    }
    TuiSessionStore store(directory);
    TuiSession session;
    std::string error;
    ASSERT_TRUE(store.load("corrupt", session, error)) << error;
    ASSERT_GE(session.messages.size(), 3U);
    EXPECT_EQ(session.messages[0].role, TuiMessage::Role::info);
    EXPECT_EQ(session.messages[1].role, TuiMessage::Role::user);
    EXPECT_EQ(session.messages[1].text, "hi\ncontinuation");
    EXPECT_EQ(session.messages[2].role, TuiMessage::Role::assistant);
    EXPECT_EQ(session.messages[2].text, "ok");
    std::filesystem::remove_all(directory, ec);
}

TEST(CliTuiChatTemplateTest, FormatsMultiTurnConversation)
{
    using namespace nexus::runtime;
    const std::vector<ChatTurn> turns = {
        {ChatRole::system, "Be brief."},
        {ChatRole::user, "Hi"},
        {ChatRole::assistant, "Hello"},
        {ChatRole::user, "Again"},
    };
    const std::string chatml =
        format_chat_messages(ChatTemplateKind::chatml, turns);
    EXPECT_NE(chatml.find("<|im_start|>system\nBe brief.<|im_end|>"),
              std::string::npos);
    EXPECT_NE(chatml.find("<|im_start|>user\nHi<|im_end|>"),
              std::string::npos);
    EXPECT_NE(chatml.find("<|im_start|>assistant\nHello<|im_end|>"),
              std::string::npos);
    EXPECT_NE(chatml.find("<|im_start|>user\nAgain<|im_end|>"),
              std::string::npos);
    EXPECT_EQ(chatml.rfind("<|im_start|>assistant\n"),
              chatml.size() - std::string("<|im_start|>assistant\n").size());

    const std::string mistral =
        format_chat_messages(ChatTemplateKind::mistral, turns);
    EXPECT_NE(mistral.find("[INST] Be brief.\n\nHi [/INST]"),
              std::string::npos);
    EXPECT_NE(mistral.find(" Hello</s>[INST] Again [/INST]"),
              std::string::npos);

    const std::string raw =
        format_chat_messages(ChatTemplateKind::none, turns);
    EXPECT_NE(raw.find("User: Hi"), std::string::npos);
    EXPECT_NE(raw.find("Assistant: Hello"), std::string::npos);
    EXPECT_NE(raw.find("Assistant:"), std::string::npos);
}

TEST(CliTuiPlainTest, RunsScriptedCommands)
{
    const std::filesystem::path directory =
        test_directory() / "plain-scripted";
    std::filesystem::remove_all(directory);

    std::istringstream input(
        "/help\n"
        "/session new\n"
        "/session save scripted\n"
        "/sessions\n"
        "/model\n"
        "/lang list\n"
        "/catalog list\n"
        "/catalog download 1\n"
        "/settings\n"
        "/stats\n"
        "/hardware\n"
        "/quit\n");
    std::ostringstream output;
    std::streambuf* previous_input = std::cin.rdbuf(input.rdbuf());
    std::streambuf* previous_output = std::cout.rdbuf(output.rdbuf());

    std::string plain = "--plain";
    std::string data_option = "--data-dir";
    std::string data_value = directory.string();
    char* arguments[] = {
        plain.data(), data_option.data(), data_value.data()};
    const int code = run_tui(3, arguments);

    std::cin.rdbuf(previous_input);
    std::cout.rdbuf(previous_output);
    const std::string text = output.str();
    std::filesystem::remove_all(directory);

    EXPECT_EQ(code, 0);
    EXPECT_NE(text.find("NEXUS"), std::string::npos);
    EXPECT_NE(text.find("Commands:"), std::string::npos);
    EXPECT_NE(text.find("Saved"), std::string::npos);
    EXPECT_NE(text.find("scripted"), std::string::npos);
    EXPECT_NE(text.find("Context:"), std::string::npos);
    EXPECT_NE(text.find("No local GGUF model found"), std::string::npos);
    EXPECT_NE(text.find("Recommended catalog model"), std::string::npos);
    EXPECT_NE(text.find("Runtime-supported catalog candidates"),
              std::string::npos);
    EXPECT_NE(text.find("Catalog candidates (runtime-supported"),
              std::string::npos);
    EXPECT_NE(text.find("Llama-3.2-3B-Instruct"), std::string::npos);
    EXPECT_NE(text.find("Source page:"), std::string::npos);
}

TEST(CliTuiPromptTest, DefaultSystemPromptIsConciseAndBilingual)
{
    const std::string prompt = default_tui_system_prompt();
    EXPECT_NE(prompt.find("concise"), std::string::npos);
    EXPECT_NE(prompt.find("multiple programming languages"),
              std::string::npos);
    EXPECT_NE(prompt.find("one correct fenced code block"),
              std::string::npos);
    EXPECT_NE(prompt.find("Japanese"), std::string::npos);
}

TEST(CliTuiRenderTest, PlainRenderingHasNoAnsiAndIncludesState)
{
    TuiRenderState state;
    state.version = "1.0.0-test";
    state.model = "tiny.gguf";
    state.backend = "CPU";
    state.status = "Ready";
    state.messages = {
        {TuiMessage::Role::user, "hello"},
        {TuiMessage::Role::assistant, "hi there"},
        {TuiMessage::Role::info, "info line"},
    };
    state.status_items = {"RAM: 1/2 GiB", "Tok/s: N/A"};
    state.input = "typed";
    const std::string output =
        render_tui_plain(state, {40, 24, true, false});
    EXPECT_EQ(output.find('\x1b'), std::string::npos);
    EXPECT_NE(output.find("tiny.gguf"), std::string::npos);
    EXPECT_NE(output.find("You> hello"), std::string::npos);
    EXPECT_NE(output.find("NEXUS> hi there"), std::string::npos);
    EXPECT_NE(output.find("RAM: 1/2 GiB"), std::string::npos);
    EXPECT_NE(output.find("> typed"), std::string::npos);
}

TEST(CliTuiRenderTest, ScreenRenderingAndWidthAreBounded)
{
    TuiRenderState state;
    state.version = "1.0.0-test";
    state.model = "tiny.gguf";
    state.backend = "CPU";
    state.status = "Ready";
    state.messages = {
        {TuiMessage::Role::user,
         "This is a long line that should wrap at the requested width."},
        {TuiMessage::Role::assistant, "```cpp\nint x = 1;\n```"},
    };
    state.status_items = {"RAM: 1/2 GiB"};
    state.input = "typed";
    const std::string screen =
        render_tui_screen(state, {40, 20, false, true});
    EXPECT_NE(screen.find("NEXUS"), std::string::npos);
    EXPECT_NE(screen.find("tiny.gguf"), std::string::npos);
    EXPECT_NE(screen.find("RAM: 1/2 GiB"), std::string::npos);
    EXPECT_NE(screen.find("```"), std::string::npos);
    EXPECT_NE(screen.find("\xE2\x94\x82 int x = 1;"), std::string::npos);
    EXPECT_NE(screen.find("> typed"), std::string::npos);
}

TEST(CliTuiRenderTest, ScreenShowsWelcomeAndCommandSuggestions)
{
    TuiRenderState state;
    state.version = "1.0.0-test";
    state.model = "tiny.gguf";
    state.backend = "NEXUS CPU Backend";
    state.status = "Ready";
    state.session = "demo";
    state.model_state = "loaded";
    state.model_count = 3;
    state.catalog_count = 5;
    state.recommended_model = "Qwen2.5-1.5B-Instruct (1.0 GiB, Q4_K_M)";
    state.working_directory = "D:\\work";
    state.welcome = true;
    state.suggestions_visible = true;
    state.suggestions_title = "Commands";
    state.suggestions = {
        {"/help", "Show categorized help", "/help", "/help"},
        {"/model", "Load or change the active model",
         "/model <name>", "/model "},
    };
    state.input = "/";
    state.status_items = {"RAM: 1/2 GiB", "Context: 0/2048",
                          "Backend: NEXUS CPU Backend"};
    const std::string screen =
        render_tui_screen(state, {100, 30, true, true});
    EXPECT_NE(screen.find("Welcome to NEXUS CLI"), std::string::npos);
    EXPECT_NE(screen.find("Commands"), std::string::npos);
    EXPECT_NE(screen.find("/model"), std::string::npos);
    EXPECT_NE(screen.find("Message"), std::string::npos);
    EXPECT_NE(screen.find("State: Ready"), std::string::npos);
    EXPECT_NE(screen.find("session: demo"), std::string::npos);
    EXPECT_NE(screen.find("Ctrl+P palette"), std::string::npos);
    EXPECT_NE(screen.find("5 catalog candidate(s)"), std::string::npos);
    EXPECT_NE(screen.find("Recommended: Qwen2.5-1.5B-Instruct"),
              std::string::npos);
    EXPECT_NE(screen.find("Working directory: D:\\work"), std::string::npos);
}

TEST(CliTuiRenderTest, ScreenNoColorAndSmallTerminalStayUsable)
{
    TuiRenderState state;
    state.version = "1.0.0-test";
    state.model = "tiny.gguf";
    state.backend = "CPU";
    state.status = "Ready";
    state.model_state = "not loaded";
    state.suggestions_visible = true;
    state.suggestions_title = "Commands";
    state.suggestions_empty = "No matching commands (候補がありません).";
    state.input = "/zz";
    state.status_items = {"RAM: 1/2 GiB"};
    const std::string screen =
        render_tui_screen(state, {40, 12, false, true});
    EXPECT_EQ(screen.find("\x1b[7m"), std::string::npos);
    EXPECT_EQ(screen.find("\x1b[36m"), std::string::npos);
    EXPECT_EQ(screen.find("\x1b[32m"), std::string::npos);
    EXPECT_NE(screen.find("NEXUS CLI"), std::string::npos);
    EXPECT_NE(screen.find("No matching commands"), std::string::npos);
    EXPECT_NE(screen.find("Message"), std::string::npos);
    EXPECT_NE(screen.find("Ctrl+P"), std::string::npos);
    EXPECT_LE(std::count(screen.begin(), screen.end(), '\n'), 12);
}

TEST(CliTuiRenderTest, ScreenHandlesLongConversationAndManySuggestions)
{
    TuiRenderState state;
    state.version = "1.0.0-test";
    state.model = "tiny.gguf";
    state.backend = "CPU";
    state.status = "Ready";
    for (int index = 0; index < 40; ++index) {
        state.messages.push_back(
            {TuiMessage::Role::user, "question " + std::to_string(index)});
        state.messages.push_back(
            {TuiMessage::Role::assistant, "answer " + std::to_string(index)});
    }
    state.suggestions_visible = true;
    state.suggestions_title = "Commands";
    for (int index = 0; index < 50; ++index) {
        state.suggestions.push_back(
            {"/command" + std::to_string(index), "description",
             "/command", "/command"});
    }
    state.suggestion_selected = 42;
    state.input = "/command";
    const std::string screen =
        render_tui_screen(state, {80, 20, true, true});
    EXPECT_FALSE(screen.empty());
    EXPECT_NE(screen.find("NEXUS CLI"), std::string::npos);
    EXPECT_NE(screen.find("question"), std::string::npos);
    EXPECT_NE(screen.find("/command"), std::string::npos);
}

TEST(CliTuiRenderTest, WideScreenShowsSidebarWithRecentSessions)
{
    TuiRenderState state;
    state.version = "1.0.0-test";
    state.model = "tiny.gguf";
    state.backend = "CPU";
    state.status = "Ready";
    state.session = "alpha";
    state.sidebar_recent_sessions = {"alpha", "beta"};
    state.sidebar_selected = 1;
    state.sidebar_focus = true;
    const std::string screen =
        render_tui_screen(state, {120, 30, true, true});
    EXPECT_NE(screen.find("New Chat"), std::string::npos);
    EXPECT_NE(screen.find("Models"), std::string::npos);
    EXPECT_NE(screen.find("Agents"), std::string::npos);
    EXPECT_NE(screen.find("Settings"), std::string::npos);
    EXPECT_NE(screen.find("Help"), std::string::npos);
    EXPECT_NE(screen.find("RECENT SESSIONS"), std::string::npos);
    EXPECT_NE(screen.find("alpha"), std::string::npos);
    EXPECT_NE(screen.find("beta"), std::string::npos);
    EXPECT_NE(screen.find("\x1b[7m"), std::string::npos);
    EXPECT_LE(std::count(screen.begin(), screen.end(), '\n'), 30);
}

TEST(CliTuiRenderTest, NarrowScreenHidesSidebar)
{
    TuiRenderState state;
    state.version = "1.0.0-test";
    state.model = "tiny.gguf";
    state.backend = "CPU";
    state.status = "Ready";
    state.sidebar_recent_sessions = {"alpha"};
    const std::string screen =
        render_tui_screen(state, {60, 24, false, true});
    EXPECT_EQ(screen.find("New Chat"), std::string::npos);
    EXPECT_EQ(screen.find("RECENT SESSIONS"), std::string::npos);
    EXPECT_NE(screen.find("NEXUS CLI"), std::string::npos);
}

TEST(CliTuiRenderTest, MultilineReplyUsesOnePrefixAndKeepsCodeIndent)
{
    TuiRenderState state;
    state.version = "1.0.0-test";
    state.model = "tiny.gguf";
    state.backend = "CPU";
    state.status = "Ready";
    state.messages = {
        {TuiMessage::Role::user, "show code"},
        {TuiMessage::Role::assistant,
         "Here is the requested code:\n"
         "```cpp\n"
         "    int x = 1;\n"
         "```\n"
         "Done."},
    };
    const std::string output =
        render_tui_plain(state, {100, 24, false, false});
    std::size_t prefixes = 0;
    std::size_t position = 0;
    while ((position = output.find("NEXUS> ", position)) !=
           std::string::npos) {
        ++prefixes;
        position += 7;
    }
    EXPECT_EQ(prefixes, 1U);
    EXPECT_NE(output.find("```cpp"), std::string::npos);
    EXPECT_NE(output.find("\xE2\x94\x82     int x = 1;"),
              std::string::npos);
    EXPECT_NE(output.find("Done."), std::string::npos);
}

TEST(CliTuiRenderTest, StreamingFenceDoesNotDuplicateTheRolePrefix)
{
    TuiRenderState state;
    state.version = "1.0.0-test";
    state.model = "tiny.gguf";
    state.backend = "CPU";
    state.status = "Generating...";
    state.messages = {
        {TuiMessage::Role::user, "write python"},
        {TuiMessage::Role::assistant,
         "Sure:\n```python\nprint(\"Hello, World!\")\n"},
    };
    const std::string output =
        render_tui_plain(state, {80, 20, false, false});
    EXPECT_EQ(output.find("NEXUS> "), output.rfind("NEXUS> "));
    EXPECT_NE(output.find("```python"), std::string::npos);
}

TEST(CliTuiRenderTest, ScreenPreservesJapaneseText)
{
    TuiRenderState state;
    state.version = "1.0.0-test";
    state.model = "テスト.gguf";
    state.backend = "CPU";
    state.status = "Ready";
    state.messages = {
        {TuiMessage::Role::user, "こんにちは、今日は何をしましょうか？"},
        {TuiMessage::Role::assistant, "日本語の回答です。\n```\nprintf(\"ok\");\n```"},
    };
    state.input = "続けてください";
    const std::string screen =
        render_tui_screen(state, {80, 24, false, true});
    EXPECT_EQ(screen.find("\xEF\xBF\xBD"), std::string::npos);
    EXPECT_NE(screen.find("こんにちは"), std::string::npos);
    EXPECT_NE(screen.find("日本語の回答"), std::string::npos);
    EXPECT_NE(screen.find("続けてください"), std::string::npos);
}


TEST(CliTuiCommandTest, ParsesNewCommands)
{
    EXPECT_EQ(parse_tui_command("/new").kind, TuiCommandKind::new_session);
    EXPECT_EQ(parse_tui_command("/undo").kind, TuiCommandKind::undo);
    EXPECT_EQ(parse_tui_command("/redo").kind, TuiCommandKind::redo);
    EXPECT_EQ(parse_tui_command("/agent plan").kind, TuiCommandKind::agent);
    EXPECT_EQ(parse_tui_command("/attach a.txt").kind, TuiCommandKind::attach);
    EXPECT_EQ(parse_tui_command("/write x.txt hello").kind,
              TuiCommandKind::write);
    EXPECT_EQ(parse_tui_command("/commands").kind, TuiCommandKind::commands);
    EXPECT_EQ(parse_tui_command("/models").kind, TuiCommandKind::unknown);
}

TEST(CliTuiFuzzyTest, MatchesSubsequenceQueries)
{
    EXPECT_TRUE(tui_fuzzy_match("hp", "/help"));
    EXPECT_TRUE(tui_fuzzy_match("", "anything"));
    EXPECT_TRUE(tui_fuzzy_match("mdl", "/model"));
    EXPECT_TRUE(tui_fuzzy_match("MDL", "/model"));
    EXPECT_FALSE(tui_fuzzy_match("xyz", "/help"));
}

TEST(CliTuiRenderTest, ScreenShowsTabsAgentAndStatus)
{
    TuiRenderState state;
    state.version = "1.0.0-test";
    state.model = "tiny.gguf";
    state.backend = "CPU";
    state.status = "Ready";
    state.session_tabs = {"alpha", "beta", "new 3"};
    state.active_tab = 1;
    state.agent_mode = "Build";
    state.working_directory = "/work";
    state.attached_files = {"note.txt"};
    state.queued_count = 1;
    state.sidebar_visible = false;
    state.messages = {
        {TuiMessage::Role::user, "hi"},
        {TuiMessage::Role::assistant, "hello"},
    };
    state.status_items = {"RAM: 1/2 GiB", "Context: 0/2048", "Tok/s: N/A"};
    const std::string screen =
        render_tui_screen(state, {120, 30, true, true});
    EXPECT_NE(screen.find("[beta]"), std::string::npos);
    EXPECT_NE(screen.find("alpha"), std::string::npos);
    EXPECT_NE(screen.find("Agent: Build"), std::string::npos);
    EXPECT_NE(screen.find("Cwd: /work"), std::string::npos);
    EXPECT_NE(screen.find("attached"), std::string::npos);
    EXPECT_NE(screen.find("queued"), std::string::npos);
}

TEST(CliTuiRenderTest, SidebarListsRequiredMenuEntries)
{
    TuiRenderState state;
    state.version = "1.0.0-test";
    state.model = "tiny.gguf";
    state.backend = "CPU";
    state.status = "Ready";
    state.sidebar_visible = true;
    state.sidebar_recent_sessions = {"alpha"};
    const std::string screen =
        render_tui_screen(state, {120, 30, true, true});
    EXPECT_NE(screen.find("New Session"), std::string::npos);
    EXPECT_NE(screen.find("Sessions"), std::string::npos);
    EXPECT_NE(screen.find("Models"), std::string::npos);
    EXPECT_NE(screen.find("Agents"), std::string::npos);
    EXPECT_NE(screen.find("Commands"), std::string::npos);
    EXPECT_NE(screen.find("Settings"), std::string::npos);
    EXPECT_NE(screen.find("Help"), std::string::npos);
    EXPECT_NE(screen.find("New Chat"), std::string::npos);
}

TEST(CliTuiRenderTest, LeaderHintShowsChords)
{
    TuiRenderState state;
    state.version = "1.0.0-test";
    state.model = "tiny.gguf";
    state.backend = "CPU";
    state.status = "Ready";
    state.leader_active = true;
    state.sidebar_visible = false;
    const std::string screen =
        render_tui_screen(state, {100, 30, true, true});
    EXPECT_NE(screen.find("Ctrl+X"), std::string::npos);
    EXPECT_NE(screen.find("B sidebar"), std::string::npos);
}


TEST(CliTuiRenderTest, ScreenUsesOpenCodeLayoutCues)
{
    TuiRenderState state;
    state.version = "1.0.0-test";
    state.model = "tiny.gguf";
    state.backend = "CPU";
    state.status = "Ready";
    state.session = "alpha";
    state.session_tabs = {"alpha"};
    state.agent_mode = "Build";
    state.sidebar_visible = true;
    state.messages = {
        {TuiMessage::Role::user, "find the homepage button"},
        {TuiMessage::Role::assistant, "I will search the codebase."},
    };
    state.status_items = {"Context: 32/4,096 (0%)"};
    const std::string screen =
        render_tui_screen(state, {120, 32, true, true});
    EXPECT_NE(screen.find("NEXUS CLI  \xC2\xB7  # alpha"),
              std::string::npos);
    EXPECT_NE(screen.find("\xE2\x94\x83"), std::string::npos);
    EXPECT_NE(screen.find("find the homepage button"), std::string::npos);
    EXPECT_NE(screen.find("Message"), std::string::npos);
    EXPECT_NE(screen.find("Build \xC2\xB7 tiny.gguf \xC2\xB7 CPU"),
              std::string::npos);
    EXPECT_NE(screen.find("Context: 32/4,096"), std::string::npos);
}


namespace {

int audit_width(std::string_view text)
{
    int width = 0;
    for (std::size_t i = 0; i < text.size();) {
        const unsigned char first = static_cast<unsigned char>(text[i]);
        if (first == 0x1b) {
            ++i;
            if (i < text.size() && text[i] == '[') {
                ++i;
                while (i < text.size()) {
                    const unsigned char code =
                        static_cast<unsigned char>(text[i]);
                    ++i;
                    if (code >= 0x40 && code <= 0x7e) {
                        break;
                    }
                }
            }
            continue;
        }
        std::uint32_t code = first;
        std::size_t length = 1;
        if ((first & 0xe0) == 0xc0) {
            code = first & 0x1f;
            length = 2;
        } else if ((first & 0xf0) == 0xe0) {
            code = first & 0x0f;
            length = 3;
        } else if ((first & 0xf8) == 0xf0) {
            code = first & 0x07;
            length = 4;
        }
        for (std::size_t j = 1; j < length && i + j < text.size(); ++j) {
            code = (code << 6) |
                   (static_cast<unsigned char>(text[i + j]) & 0x3f);
        }
        i += length;
        const bool wide =
            (code >= 0x1100 &&
             (code <= 0x115f || code == 0x2329 || code == 0x232a ||
              (code >= 0x2e80 && code <= 0xa4cf) ||
              (code >= 0xac00 && code <= 0xd7a3) ||
              (code >= 0xf900 && code <= 0xfaff) ||
              (code >= 0xff00 && code <= 0xff60) ||
              (code >= 0xffe0 && code <= 0xffe6) ||
              (code >= 0x1f300 && code <= 0x1faff)));
        width += wide ? 2 : 1;
    }
    return width;
}

std::vector<std::string> audit_lines(const std::string& screen)
{
    std::vector<std::string> lines;
    std::size_t start = 0;
    while (start <= screen.size()) {
        const std::size_t end = screen.find("\r\n", start);
        if (end == std::string::npos) {
            lines.push_back(screen.substr(start));
            break;
        }
        lines.push_back(screen.substr(start, end - start));
        start = end + 2;
    }
    return lines;
}

TuiRenderState audit_state()
{
    TuiRenderState state;
    state.version = "1.0.0-test";
    state.model = "qwen2.5-1.5b-instruct-q4_k_m.gguf";
    state.backend = "NEXUS CPU Backend";
    state.status = "Ready";
    state.session = "alpha";
    state.session_tabs = {"alpha", "beta"};
    state.active_tab = 0;
    state.agent_mode = "Build";
    state.messages = {
        {TuiMessage::Role::user, "Hello World"},
        {TuiMessage::Role::assistant,
         "# Heading\n\n- item one\n- item two\n\n> quote\n\n"
         "**bold** and `code`\n\n```cpp\nint x = 1;\n```\n\nAfter."},
    };
    state.status_items = {"RAM: 1/2 GiB", "Context: 32/4,096 (0%)",
                          "Tok/s: 1.0"};
    state.working_directory = "D:\\work";
    state.notices = {{TuiMessage::Role::info, "Loaded tiny.gguf"}};
    return state;
}

} // namespace

TEST(CliTuiRenderTest, ScreenFitsCommonTerminalSizes)
{
    const int widths[] = {40, 50, 60, 70, 80, 100, 120, 140, 160, 200};
    const int heights[] = {12, 25, 40};
    for (const int width : widths) {
        for (const int height : heights) {
            TuiRenderState state = audit_state();
            const std::string screen = render_tui_screen(
                state, {width, height, false, true});
            const auto lines = audit_lines(screen);
            EXPECT_LE(static_cast<int>(lines.size()), height)
                << width << "x" << height;
            for (const std::string& line : lines) {
                EXPECT_LE(audit_width(line), width)
                    << width << "x" << height << ": " << line;
            }
            EXPECT_NE(screen.find("Message"), std::string::npos)
                << width << "x" << height;
            EXPECT_NE(screen.find("After."), std::string::npos)
                << width << "x" << height;
        }
    }
}

TEST(CliTuiRenderTest, LongWordsAndUrlsWrapWithoutLoss)
{
    TuiRenderState state = audit_state();
    state.messages.clear();
    state.messages.push_back(
        {TuiMessage::Role::user, "https://example.test/very/long/url"});
    state.messages.push_back(
        {TuiMessage::Role::assistant,
         "prefix " + std::string(240, 'A') + " TAIL"});
    const std::string screen =
        render_tui_screen(state, {60, 24, false, true});
    for (const std::string& line : audit_lines(screen)) {
        EXPECT_LE(audit_width(line), 60);
    }
    EXPECT_NE(screen.find("TAIL"), std::string::npos);
    EXPECT_NE(screen.find("example.test"), std::string::npos);
}

TEST(CliTuiRenderTest, JapaneseAndEmojiWrapAtDisplayWidth)
{
    TuiRenderState state = audit_state();
    state.messages.clear();
    state.messages.push_back(
        {TuiMessage::Role::assistant,
         [] {
             std::string text = "日本語の長い回答です。";
             for (int i = 0; i < 30; ++i) {
                 text += "日";
             }
             text += "終端 😀";
             return text;
         }()});
    const std::string screen =
        render_tui_screen(state, {60, 24, false, true});
    EXPECT_EQ(screen.find("\xEF\xBF\xBD"), std::string::npos);
    EXPECT_NE(screen.find("終端"), std::string::npos);
    EXPECT_NE(screen.find("😀"), std::string::npos);
    for (const std::string& line : audit_lines(screen)) {
        EXPECT_LE(audit_width(line), 60);
    }
}

TEST(CliTuiRenderTest, MarkdownBlocksRenderWithoutMarkers)
{
    TuiRenderState state = audit_state();
    state.sidebar_visible = false;
    const std::string screen =
        render_tui_screen(state, {100, 34, false, true});
    EXPECT_NE(screen.find("Heading"), std::string::npos);
    EXPECT_EQ(screen.find("# Heading"), std::string::npos);
    EXPECT_NE(screen.find("• item one"), std::string::npos);
    EXPECT_NE(screen.find("│ quote"), std::string::npos);
    EXPECT_NE(screen.find("bold"), std::string::npos);
    EXPECT_NE(screen.find("code"), std::string::npos);
    EXPECT_NE(screen.find("int x = 1;"), std::string::npos);
    EXPECT_NE(screen.find("After."), std::string::npos);
}

TEST(CliTuiRenderTest, ControlSequencesAreNotRendered)
{
    TuiRenderState state = audit_state();
    state.messages = {
        {TuiMessage::Role::assistant,
         "safe \x1b[31mred\x1b[0m text\x07 end"},
    };
    const std::string screen =
        render_tui_screen(state, {80, 24, false, true});
    EXPECT_EQ(screen.find("\x1b[31m"), std::string::npos);
    EXPECT_EQ(screen.find("\x07"), std::string::npos);
    EXPECT_NE(screen.find("safe red text end"), std::string::npos);
}

TEST(CliTuiRenderTest, ResizeLargerAndSmallerKeepsContent)
{
    TuiRenderState state = audit_state();
    for (const auto& size : {std::pair<int, int>{120, 30},
                             std::pair<int, int>{80, 25},
                             std::pair<int, int>{50, 20},
                             std::pair<int, int>{120, 30}}) {
        const std::string screen = render_tui_screen(
            state, {size.first, size.second, false, true});
        for (const std::string& line : audit_lines(screen)) {
            EXPECT_LE(audit_width(line), size.first);
        }
        EXPECT_NE(screen.find("Message"), std::string::npos);
        EXPECT_NE(screen.find("After."), std::string::npos);
    }
}

TEST(CliTuiRenderTest, ScrollingChangesTheVisibleWindow)
{
    TuiRenderState state = audit_state();
    state.messages.clear();
    for (int i = 0; i < 40; ++i) {
        state.messages.push_back(
            {TuiMessage::Role::user, "question " + std::to_string(i)});
        state.messages.push_back(
            {TuiMessage::Role::assistant, "answer " + std::to_string(i)});
    }
    state.sidebar_visible = false;
    state.scroll = 0;
    const std::string bottom =
        render_tui_screen(state, {80, 20, false, true});
    state.scroll = 60;
    const std::string older =
        render_tui_screen(state, {80, 20, false, true});
    EXPECT_NE(bottom, older);
    EXPECT_NE(bottom.find("answer 39"), std::string::npos);
    for (const std::string& line : audit_lines(older)) {
        EXPECT_LE(audit_width(line), 80);
    }
}


TEST(CliTuiRenderTest, RuntimeStatusStaysOutOfTheAnswerBody)
{
    TuiRenderState state = audit_state();
    state.messages = {
        {TuiMessage::Role::user, "Hello World"},
        {TuiMessage::Role::assistant, "Hello, World!"},
    };
    state.notices = {{TuiMessage::Role::info, "Loaded tiny.gguf"},
                     {TuiMessage::Role::error, "example error"}};
    const std::string screen =
        render_tui_screen(state, {80, 25, false, true});
    EXPECT_EQ(screen.find("finish:"), std::string::npos);
    EXPECT_NE(screen.find("Loaded tiny.gguf"), std::string::npos);
    EXPECT_NE(screen.find("example error"), std::string::npos);
    EXPECT_NE(screen.find("Hello, World!"), std::string::npos);
}
