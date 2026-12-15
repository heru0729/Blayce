#include "nexus/runtime/chat_template.h"

#include <gtest/gtest.h>

#include <string>

using namespace nexus::runtime;

TEST(ChatTemplateTest, DetectsKnownMetadata)
{
    EXPECT_EQ(detect_chat_template("[INST] {{ user }} [/INST]", "llama", "")
                  .kind,
              ChatTemplateKind::mistral);
    EXPECT_EQ(detect_chat_template("<|im_start|>user", "qwen2", "").kind,
              ChatTemplateKind::chatml);
    EXPECT_EQ(detect_chat_template("<|start_header_id|>user", "llama", "").kind,
              ChatTemplateKind::llama3);
    EXPECT_EQ(detect_chat_template("<start_of_turn>user", "gemma", "").kind,
              ChatTemplateKind::gemma);
    EXPECT_EQ(detect_chat_template("{{'<｜User｜>' + content}}", "qwen2", "")
                  .kind,
              ChatTemplateKind::deepseek);
    const auto unknown =
        detect_chat_template("{{ custom_template }}", "llama", "");
    EXPECT_EQ(unknown.kind, ChatTemplateKind::none);
    EXPECT_EQ(unknown.name, "Custom (raw)");
    EXPECT_FALSE(unknown.detected);
}

TEST(ChatTemplateTest, UsesArchitectureFallbackOnlyWithoutMetadata)
{
    EXPECT_EQ(detect_chat_template("", "qwen2", "").kind,
              ChatTemplateKind::chatml);
    EXPECT_EQ(detect_chat_template("", "gemma", "").kind,
              ChatTemplateKind::gemma);
    EXPECT_EQ(detect_chat_template("", "llama", "Mistral-7B").kind,
              ChatTemplateKind::mistral);
    EXPECT_EQ(detect_chat_template("", "llama", "Llama-3.2-3B").kind,
              ChatTemplateKind::llama3);
    EXPECT_EQ(detect_chat_template("", "llama", "unknown").kind,
              ChatTemplateKind::none);
}

TEST(ChatTemplateTest, FormatsSingleTurn)
{
    EXPECT_EQ(format_chat_prompt(ChatTemplateKind::mistral, "Be brief.", "Hi"),
              "[INST] Be brief.\n\nHi [/INST]");
    EXPECT_EQ(format_chat_prompt(ChatTemplateKind::chatml, "Be brief.", "Hi"),
              "<|im_start|>system\nBe brief.<|im_end|>\n"
              "<|im_start|>user\nHi<|im_end|>\n"
              "<|im_start|>assistant\n");
    EXPECT_EQ(format_chat_prompt(ChatTemplateKind::llama3, "Be brief.", "Hi"),
              "<|start_header_id|>system<|end_header_id|>\n\nBe brief.<|eot_id|>"
              "<|start_header_id|>user<|end_header_id|>\n\nHi<|eot_id|>"
              "<|start_header_id|>assistant<|end_header_id|>\n\n");
    EXPECT_EQ(format_chat_prompt(ChatTemplateKind::gemma, "Be brief.", "Hi"),
              "<start_of_turn>user\nBe brief.\n\nHi<end_of_turn>\n"
              "<start_of_turn>model\n");
    EXPECT_EQ(format_chat_prompt(ChatTemplateKind::deepseek, "Be brief.",
                                 "Hi"),
              "Be brief.<｜User｜>Hi<｜Assistant｜><think>\n");
    EXPECT_EQ(format_chat_prompt(ChatTemplateKind::deepseek, "", "Hi"),
              "<｜User｜>Hi<｜Assistant｜><think>\n");
    EXPECT_EQ(format_chat_prompt(ChatTemplateKind::none, "Be brief.", "Hi"),
              "Be brief.\n\nHi");
    EXPECT_EQ(format_chat_prompt(ChatTemplateKind::none, "", "Hi"), "Hi");
}

TEST(ChatTemplateTest, FormatsDeepSeekMultiTurn)
{
    const std::vector<ChatTurn> turns = {
        {ChatRole::system, "Be brief."},
        {ChatRole::user, "Hi"},
        {ChatRole::assistant, "<think>\nreasoning\n</think>\nHello."},
        {ChatRole::user, "Again"},
    };
    EXPECT_EQ(format_chat_messages(ChatTemplateKind::deepseek, turns, true),
              "Be brief.<｜User｜>Hi<｜Assistant｜>\nHello."
              "<｜end▁of▁sentence｜><｜User｜>Again"
              "<｜Assistant｜><think>\n");
}
