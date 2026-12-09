#include "tui.h"

#include "nexus/runtime/chat_template.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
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
