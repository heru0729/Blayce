# Phase 13 Report — Tokenizer and Chat Template Compatibility

Date: 2026-12-01
Status: PARTIAL. Chat template framework and Mistral validation are complete;
GPT-2 BPE-family tokenizers and non-Mistral model templates are not validated.

## 1. Chat Template implementation

Runtime API: `nexus/runtime/chat_template.h`

- `detect_chat_template()` reads `tokenizer.chat_template` metadata and detects:
  - Mistral (`[INST] ... [/INST]`)
  - ChatML (`<|im_start|>`)
  - Llama 3 (`<|start_header_id|>`)
  - Gemma (`<start_of_turn>`)
- Unknown custom templates return Raw rather than a guessed format.
- Architecture/name fallback is used only when template metadata is absent.
- `format_chat_prompt()` supports single system+user turn formatting for the
  four known families and Raw.
- BOS/EOS are left to the tokenizer/Engine; no double-BOS is added.

Unit tests cover detection and exact formatting strings.

## 2. Engine/Hub integration

- `EngineInfo` exposes `chat_template` and `chat_template_name`.
- Engine load detects the model template from GGUF metadata.
- Hub Chat now has:
  - Template selector: Raw, Auto (model default), Mistral, ChatML, Llama 3,
    Gemma
  - System Prompt field
  - Formatted prompt is sent to the Engine; the transcript shows the user text
- Auto uses the model's detected template.

## 3. Real validation

Mistral-7B-Instruct-v0.3 Q4_K_M:

- Detected template: `Mistral`.
- Hub/CLI chat prompt with system instruction and user question produced the
  same text as llama.cpp `/v1/chat/completions` for 20 greedy tokens.
- Raw completion also matched llama.cpp exactly.

The Mistral template formatting is therefore validated against a real model and
external reference.

## 4. Tokenizer status

Implemented and validated:

- `tokenizer.ggml.model=llama` SentencePiece BPE (CJK/byte fallback, specials,
  BOS/EOS) — TinyLlama and Mistral.

Not implemented/validated:

- GPT-2 BPE / tiktoken-style tokenizers used by Qwen2.5, Llama 3, and some
  other families. Qwen2.5-1.5B GGUF metadata was inspected (151936 tokens,
  `qwen2` architecture), but tokenizer inference and Qwen2 graph inference are
  not claimed.
- ChatML/Llama 3/Gemma formatters have unit tests but no real-model validation
  in this environment.

## 5. Result

Phase 13 is **partial**: multi-template formatting, detection, Hub integration,
and Mistral real-model parity are complete. Multiple tokenizer families remain
unimplemented; final RC documentation must not claim them.
