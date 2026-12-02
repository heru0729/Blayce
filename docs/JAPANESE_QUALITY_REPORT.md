# Japanese Generation Quality Report

Date: 2026-12-03
Scope: development branch after RC.7.

## Method

Automated run: `scripts/verify-japanese.ps1`.

- TinyLlama 1.1B Chat Q4_K_M: CPU, context 1024, ChatML template.
- Mistral 7B Instruct v0.3 Q4_K_M: Vulkan, context 2048, Mistral template.
- Greedy sampling, 64 new tokens, 8 threads, six Japanese prompts.
- Raw Bytes are captured from the CLI stdout file and decoded as UTF-8. The
  Windows console code page is not used for the stored evidence.
- Automated checks count characters, Japanese codepoints, replacement
  characters (U+FFFD), and check basic instruction outcomes. Subjective quality
  is reported separately and is not treated as a pass.

## Automated measurements

| Model | Prompt | Chars | Japanese codepoints | U+FFFD | Outcome check |
|---|---|---:|---:|---:|---|
| TinyLlama | self-introduction | 185 | 0 | 0 | Japanese requested; output was English |
| TinyLlama | four seasons | 243 | 0 | 0 | Japanese requested; output was English |
| TinyLlama | translation | 42 | 0 | 0 | English sentence not reliably translated |
| TinyLlama | Python sum | 148 | 0 | 0 | Code fragment, no Japanese |
| TinyLlama | summary | 323 | 0 | 0 | Japanese requested; output was English |
| TinyLlama | greeting | 43 | 0 | 0 | English continuation |
| Mistral | self-introduction | 62 | 46 | 1 | Japanese response; truncated at 64 tokens |
| Mistral | four seasons | 62 | 31 | 0 | Japanese response; only spring and summer |
| Mistral | translation | 282 | 0 | 0 | “The cat is sleeping on the desk.” present |
| Mistral | Python sum | 108 | 28 | 0 | Japanese explanation + Python `def sum_to_10()` |
| Mistral | summary | 44 | 35 | 0 | Concise Japanese summary of NEXUS |
| Mistral | greeting | 59 | 51 | 0 | Japanese response with one non-Japanese token |

The single U+FFFD in the Mistral self-introduction occurred at the 64-token
cutoff and is not evidence of corrupted storage. Raw UTF-8 files decodes
correctly. The product should still avoid emitting a replacement character
when a generation limit cuts a multi-byte character; this is recorded as a
quality issue for follow-up rather than hidden.

## Subjective assessment

| Model | Criterion | Observation | Rating |
|---|---|---|---|
| Mistral | Japanese naturalness | Mostly natural, polite register; occasional non-Japanese token | Fair |
| Mistral | Instruction following | Translation and summary good; seasons incomplete; code cut off by token limit | Fair |
| Mistral | Long-form | Not assessed beyond 64 tokens | Not tested |
| Mistral | Conversation | Understandable but one Korean-like character appeared | Fair |
| TinyLlama | Japanese naturalness | Did not answer in Japanese in any run | Poor |
| TinyLlama | Instruction following | Followed the general task in English/code, not the language request | Poor |
| TinyLlama | Conversation | Short English replies | Poor |

Mistral passes the automated encoding checks and produces usable Japanese for
translation, summarization, and explanation. TinyLlama is not a viable Japanese
assistant in this configuration; the Hub should not imply otherwise.

## Reproducible command

```powershell
powershell -ExecutionPolicy Bypass -File scripts\verify-japanese.ps1 `
  -Nexus build\cli\nexus.exe `
  -TinyLlama C:\models\tinyllama-1.1b-chat-v1.0.Q4_K_M.gguf `
  -Mistral C:\models\Mistral-7B-Instruct-v0.3-Q4_K_M.gguf
```

## Remaining manual evaluation

- Native-speaker scoring of naturalness, honorifics, and instruction following.
- Longer generations, multi-turn context, and Japanese code comments.
- Japanese IME composition and copy/paste through Hub.
- Model-specific prompt-template review for TinyLlama; no claim is made that
  ChatML is the best template for every TinyLlama checkpoint.

Tracked as MVQ-06. The automated run is evidence, not a substitute for a
native-speaker release sign-off.
