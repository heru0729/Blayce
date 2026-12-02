# Japanese Generation Quality Report

Date: 2026-12-03
Scope: development branch after RC.8; runtime UTF-8 flush fix included in RC.9.

## Method

Automated run: `scripts/verify-japanese.ps1`.

- TinyLlama 1.1B Chat Q4_K_M: CPU, context 1024, ChatML template.
- Mistral 7B Instruct v0.3 Q4_K_M: Vulkan, context 2048, Mistral template.
- Greedy sampling, 8 threads, eight Japanese prompts. Most prompts use 64 new
  tokens; code/keigo use 96 and the long-form prompt uses 128.
- Raw bytes are captured from the CLI stdout file and decoded as UTF-8. The
  Windows console code page is not used for the stored evidence.
- Automated checks count characters, Japanese codepoints, replacement
  characters (U+FFFD), check for empty output/nonzero exits, and record basic
  instruction outcomes. The command exits nonzero if any U+FFFD is found.
  Subjective quality is reported separately and is not treated as a pass.

## Automated measurements

| Model | Prompt | Chars | Japanese codepoints | U+FFFD | Outcome check |
|---|---|---:|---:|---:|---|
| TinyLlama | self-introduction | 185 | 0 | 0 | Japanese requested; output was English |
| TinyLlama | four seasons | 243 | 0 | 0 | Japanese requested; output was English |
| TinyLlama | translation | 42 | 0 | 0 | English sentence not reliably translated |
| TinyLlama | Python sum (96 tokens) | 188 | 11 | 0 | Japanese intro + complete Python function |
| TinyLlama | summary | 323 | 0 | 0 | Japanese requested; output was English |
| TinyLlama | greeting | 43 | 0 | 0 | English continuation |
| TinyLlama | keigo (96 tokens) | 447 | 0 | 0 | English output despite Japanese request |
| TinyLlama | long (128 tokens) | 515 | 0 | 0 | English output despite Japanese request |
| Mistral | self-introduction | 61 | 46 | 0 | Japanese response; cut at 64 tokens |
| Mistral | four seasons | 62 | 31 | 0 | Japanese response; only spring and summer |
| Mistral | translation | 282 | 0 | 0 | “The cat is sleeping on the desk.” present |
| Mistral | Python sum (96 tokens) | 179 | 28 | 0 | Japanese explanation + complete Python function |
| Mistral | summary | 44 | 35 | 0 | Concise Japanese summary of NEXUS |
| Mistral | greeting | 59 | 51 | 0 | Japanese response with one non-Japanese token |
| Mistral | keigo (96 tokens) | 85 | 62 | 0 | Polite business report; some awkward honorifics |
| Mistral | long (128 tokens) | 159 | 85 | 0 | Natural but factually invented NEXUS acronym; incomplete |

The RC.9 runtime fix drops an incomplete trailing UTF-8 sequence at a
max-token cutoff instead of emitting U+FFFD. Re-running the self-introduction
after the fix produced 0 replacement characters. Raw output files are valid
UTF-8; the apparent mojibake in a CP932 console is a display issue, not the
stored bytes.

## Subjective assessment

| Model | Criterion | Observation | Rating |
|---|---|---|---|
| Mistral | Japanese naturalness | Mostly natural, polite register; occasional non-Japanese token | Fair |
| Mistral | Instruction following | Translation, summary, code, and greeting good; seasons incomplete; long-form contains a fabricated acronym | Fair |
| Mistral | Long-form | 159 Japanese characters, incomplete at the token limit; natural style, weak factual grounding | Fair |
| Mistral | Keigo | Business-report structure is usable; honorifics are partly awkward | Fair |
| Mistral | Conversation | Understandable but one Korean-like character appeared | Fair |
| TinyLlama | Japanese naturalness | Only the code prompt produced Japanese text; other responses were English | Poor |
| TinyLlama | Instruction following | Did not honor the Japanese-language request in most runs | Poor |
| TinyLlama | Conversation | Short English replies | Poor |

Mistral passes the automated encoding checks and produces usable Japanese for
translation, summarization, code explanation, and short business writing.
Long-form factual accuracy and honorific polish still need native-speaker
review. TinyLlama is not a viable Japanese assistant in this configuration;
the Hub should not imply otherwise.

## Reproducible command

```powershell
powershell -ExecutionPolicy Bypass -File scripts\verify-japanese.ps1 `
  -Nexus build\cli\nexus.exe `
  -TinyLlama C:\models\tinyllama-1.1b-chat-v1.0.Q4_K_M.gguf `
  -Mistral C:\models\Mistral-7B-Instruct-v0.3-Q4_K_M.gguf
```

## Remaining manual evaluation

- Native-speaker scoring of naturalness, honorifics, and instruction following.
- Multi-turn context and longer factual generations beyond 128 tokens.
- Japanese IME composition and copy/paste through Hub.
- Model-specific prompt-template review for TinyLlama; no claim is made that
  ChatML is the best template for every TinyLlama checkpoint.

Tracked as MVQ-06. The automated run is evidence, not a substitute for a
native-speaker release sign-off.
