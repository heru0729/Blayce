"use strict";
/* NEXUS GUI — nexus-server (OpenAI互換API) への薄いWebクライアント。
   依存なし。会話と設定はlocalStorageに保存する（既存conversations形式とは
   未互換。詳細は gui/README.md）。 */

/* ================= ユーティリティ ================= */

function escapeHtml(text) {
  return String(text)
    .replace(/&/g, "&amp;")
    .replace(/</g, "&lt;")
    .replace(/>/g, "&gt;")
    .replace(/"/g, "&quot;")
    .replace(/'/g, "&#39;");
}

/* バージョン比較（純粋関数）。"v1.1.0" / "1.1" / "1.1.0-rc.1" 等を受け付け、
   数値部分だけを比較する。解釈できない場合は null / false を返す。 */
function parseVersion(value) {
  if (typeof value !== "string") return null;
  const match = value.trim().match(/^v?(\d+)\.(\d+)(?:\.(\d+))?/);
  if (!match) return null;
  return [Number(match[1]), Number(match[2]), Number(match[3] || 0)];
}
function compareVersions(a, b) {
  const pa = parseVersion(a);
  const pb = parseVersion(b);
  if (!pa || !pb) return null;
  for (let i = 0; i < 3; i++) {
    if (pa[i] !== pb[i]) return pa[i] > pb[i] ? 1 : -1;
  }
  return 0;
}
function isNewerVersion(latest, current) {
  return compareVersions(latest, current) === 1;
}

/* 簡易Markdown: コードブロック / 見出し / リスト / 太字 / インラインコード。
   先に全体をHTMLエスケープしてから変換するので、モデル出力によるXSSは起きない。 */
function renderMarkdown(source) {
  const codeBlocks = [];
  let text = String(source).replace(/```[^\n`]*\n([\s\S]*?)(?:```|$)/g,
    (_match, code) => {
      codeBlocks.push(code.replace(/\n$/, ""));
      return "\u0000CODE" + (codeBlocks.length - 1) + "\u0000";
    });
  text = escapeHtml(text);

  const inline = (line) => line
    .replace(/`([^`\n]+)`/g, "<code>$1</code>")
    .replace(/\*\*([^*\n]+)\*\*/g, "<strong>$1</strong>");

  const lines = text.split("\n");
  const html = [];
  let listTag = null;
  let paragraph = [];
  const flushParagraph = () => {
    if (paragraph.length > 0) {
      html.push("<p>" + paragraph.map(inline).join("<br>") + "</p>");
      paragraph = [];
    }
  };
  const closeList = () => {
    if (listTag) { html.push("</" + listTag + ">"); listTag = null; }
  };

  for (const rawLine of lines) {
    const line = rawLine.trimEnd();
    const codeRef = line.trim().match(/^\u0000CODE(\d+)\u0000$/);
    if (codeRef) {
      flushParagraph(); closeList();
      html.push("<pre><code>" +
        escapeHtml(codeBlocks[Number(codeRef[1])]) + "</code></pre>");
      continue;
    }
    const heading = line.match(/^(#{1,3})\s+(.*)$/);
    if (heading) {
      flushParagraph(); closeList();
      const level = heading[1].length;
      html.push("<h" + level + ">" + inline(heading[2]) + "</h" + level + ">");
      continue;
    }
    const unordered = line.match(/^\s*[-*]\s+(.*)$/);
    const ordered = line.match(/^\s*\d+[.)]\s+(.*)$/);
    if (unordered || ordered) {
      flushParagraph();
      const tag = unordered ? "ul" : "ol";
      if (listTag !== tag) { closeList(); html.push("<" + tag + ">"); listTag = tag; }
      html.push("<li>" + inline((unordered || ordered)[1]) + "</li>");
      continue;
    }
    if (line.trim() === "") { flushParagraph(); closeList(); continue; }
    closeList();
    paragraph.push(line);
  }
  flushParagraph(); closeList();
  return html.join("\n");
}

/* DeepSeek-R1系などの思考過程を本文と分離する（純粋関数）。
   チャットテンプレートがプロンプト末尾に <think> を置くモデルでは、
   生成テキストに開きタグは含まれず「思考…</think>回答」の形になるため、
   対応する開きタグの無い </think> より前も思考として扱う。
   ストリーミング中で閉じタグ未着の場合、開きタグがあればその先を、
   無ければ assumeThinking（思考モデルと分かっている場合）のときだけ
   全文を思考として扱い、thinkingOpen=true を返す。 */
function splitThinkContent(content, options) {
  const text = String(content || "");
  const assumeThinking = Boolean(options && options.assumeThinking);
  const thinkingParts = [];
  const bodyParts = [];
  let hasThink = false;
  let thinkingOpen = false;
  let rest = text;
  for (;;) {
    const openIndex = rest.indexOf("<think>");
    const closeIndex = rest.indexOf("</think>");
    if (closeIndex !== -1 &&
        (openIndex === -1 || closeIndex < openIndex)) {
      thinkingParts.push(rest.slice(0, closeIndex));
      hasThink = true;
      rest = rest.slice(closeIndex + "</think>".length);
      continue;
    }
    if (openIndex !== -1) {
      bodyParts.push(rest.slice(0, openIndex));
      const afterOpen = rest.slice(openIndex + "<think>".length);
      const endIndex = afterOpen.indexOf("</think>");
      hasThink = true;
      if (endIndex === -1) {
        thinkingParts.push(afterOpen);
        thinkingOpen = true;
        rest = "";
        break;
      }
      thinkingParts.push(afterOpen.slice(0, endIndex));
      rest = afterOpen.slice(endIndex + "</think>".length);
      continue;
    }
    break;
  }
  bodyParts.push(rest);
  if (!hasThink && assumeThinking && text.trim() !== "") {
    return { thinking: text.trim(), body: "", hasThink: true,
             thinkingOpen: true };
  }
  return {
    thinking: thinkingParts.map((part) => part.trim())
      .filter(Boolean).join("\n\n"),
    body: bodyParts.map((part) => part.trim()).filter(Boolean)
      .join("\n\n"),
    hasThink,
    thinkingOpen,
  };
}

// モデル名から思考モデル（生成が思考過程から始まる）かを推定する。
function isReasoningModelName(name) {
  return /deepseek[-_ ]?r1|\br1\b|qwq|thinking/i.test(String(name || ""));
}

/* SSEストリームの増分パーサ。push()に文字列チャンクを渡すと、
   完成したイベントのdata文字列配列を返す。 */
function createSseParser() {
  let buffer = "";
  return {
    push(chunk) {
      buffer += chunk;
      const events = [];
      let index;
      while ((index = buffer.search(/\r?\n\r?\n/)) !== -1) {
        const match = buffer.match(/\r?\n\r?\n/);
        const block = buffer.slice(0, index);
        buffer = buffer.slice(index + match[0].length);
        const dataLines = [];
        for (const line of block.split(/\r?\n/)) {
          if (line.startsWith("data:")) {
            dataLines.push(line.slice(5).replace(/^ /, ""));
          }
          /* ":" で始まるコメント行（: connected 等）は無視 */
        }
        if (dataLines.length > 0) events.push(dataLines.join("\n"));
      }
      return events;
    },
    flush() {
      const rest = buffer;
      buffer = "";
      if (!rest.trim()) return [];
      const dataLines = [];
      for (const line of rest.split(/\r?\n/)) {
        if (line.startsWith("data:")) {
          dataLines.push(line.slice(5).replace(/^ /, ""));
        }
      }
      return dataLines.length > 0 ? [dataLines.join("\n")] : [];
    },
  };
}

function formatBytes(bytes) {
  if (typeof bytes !== "number" || !Number.isFinite(bytes)) return null;
  const units = ["B", "KiB", "MiB", "GiB", "TiB"];
  let value = bytes;
  let unit = 0;
  while (value >= 1024 && unit < units.length - 1) {
    value /= 1024; unit += 1;
  }
  return value.toFixed(unit === 0 ? 0 : 2) + " " + units[unit];
}

function newId() {
  return Date.now().toString(36) + "-" +
    Math.random().toString(36).slice(2, 9);
}


/* ================= 添付・書き出し・保存済み会話（純粋関数） ================= */

const MAX_ATTACHMENT_BYTES = 256 * 1024;
const MAX_ATTACHMENT_TOTAL_BYTES = 512 * 1024;

// 添付ファイル群をユーザーメッセージ末尾に付けるブロックにする。
function attachmentBlock(attachments) {
  return attachments.map((file) =>
    "\n\n--- 添付ファイル: " + file.name + " ---\n```" +
    attachmentLanguage(file.name) + "\n" +
    file.content.replace(/```/g, "``\\`") +
    (file.content.endsWith("\n") ? "" : "\n") + "```").join("");
}

function sanitizeFilename(name) {
  const cleaned = String(name || "")
    .replace(/[<>:"/\\|?*\u0000-\u001f]/g, "-")
    .replace(/[. ]+$/, "")
    .slice(0, 80);
  return cleaned || "nexus-conversation";
}

function buildExportMarkdown(conversation) {
  const lines = ["# " + (conversation.title || "無題の会話"), ""];
  if (conversation.model) lines.push("- モデル: " + conversation.model);
  lines.push("- 書き出し: " + new Date().toISOString(), "");
  for (const message of conversation.messages) {
    lines.push("## " + (message.role === "user" ? "あなた" : "NEXUS"), "");
    if (message.reasoning) {
      lines.push("<details><summary>思考過程</summary>", "",
        message.reasoning, "", "</details>", "");
    }
    lines.push(message.content, "");
  }
  return lines.join("\n");
}

function buildExportText(conversation) {
  const lines = [(conversation.title || "無題の会話"), ""];
  for (const message of conversation.messages) {
    lines.push((message.role === "user" ? "You: " : "NEXUS: ") +
      message.content, "");
  }
  return lines.join("\n");
}

// /v1/saved-conversations/{file} の応答をlocalStorage会話形式へ変換する。
// infoロールは保存対象外のため取り込まない。
function savedImportConversation(payload, id, now) {
  const messages = (payload.messages || [])
    .filter((m) => m.role === "user" || m.role === "assistant")
    .map((m) => ({ role: m.role, content: m.content }));
  return {
    id,
    title: payload.name || payload.file || "保存済み会話",
    createdAt: now,
    updatedAt: now,
    model: "",
    messages,
    importedFrom: payload.file || "",
  };
}


/* ================= v2: 会話・プリセット・添付・統計（純粋関数） =================
   すべてNode単体確認用にexportする。localStorageやDOMには触らない。 */

// 旧形式（pinned/titleCustom等が無い）も読めるよう正規化する。
// 解釈できないものは null。未知フィールドは保持する（前方互換）。
function normalizeConversation(raw) {
  if (!raw || typeof raw !== "object" || Array.isArray(raw)) return null;
  if (!Array.isArray(raw.messages)) return null;
  const messages = [];
  for (const message of raw.messages) {
    if (!message || typeof message !== "object") continue;
    if (message.role !== "user" && message.role !== "assistant") continue;
    if (typeof message.content !== "string") continue;
    messages.push({ ...message });
  }
  const createdAt = typeof raw.createdAt === "number" ? raw.createdAt
    : (typeof raw.updatedAt === "number" ? raw.updatedAt : 0);
  const updatedAt = typeof raw.updatedAt === "number" ? raw.updatedAt
    : createdAt;
  return {
    ...raw,
    id: typeof raw.id === "string" && raw.id ? raw.id : "",
    title: typeof raw.title === "string" ? raw.title : "",
    titleCustom: Boolean(raw.titleCustom),
    pinned: Boolean(raw.pinned),
    createdAt,
    updatedAt,
    model: typeof raw.model === "string" ? raw.model : "",
    messages,
  };
}

// ピン留めを先頭に、各グループ内は更新日時の新しい順。
function sortConversations(conversations) {
  return [...(Array.isArray(conversations) ? conversations : [])]
    .sort((a, b) => {
      const pinDiff = (b.pinned ? 1 : 0) - (a.pinned ? 1 : 0);
      if (pinDiff !== 0) return pinDiff;
      return (b.updatedAt || 0) - (a.updatedAt || 0);
    });
}

// タイトル・モデル名・本文（思考過程含む）への部分一致検索。
function conversationMatchesQuery(conversation, query) {
  const q = String(query || "").trim().toLowerCase();
  if (!q) return true;
  if (!conversation) return false;
  const haystacks = [conversation.title || "", conversation.model || ""];
  for (const message of conversation.messages || []) {
    haystacks.push(message.content || "");
    if (message.reasoning) haystacks.push(message.reasoning);
  }
  return haystacks.some((text) => text.toLowerCase().includes(q));
}

function filterConversations(conversations, query) {
  return sortConversations(conversations)
    .filter((conversation) => conversationMatchesQuery(conversation, query));
}

// 名前変更の検証。空・空白のみは null（変更しない）。
function validateConversationTitle(title) {
  const trimmed = String(title == null ? "" : title).trim().slice(0, 120);
  return trimmed ? trimmed : null;
}

/* ---- システムプロンプト / 生成パラメータのプリセット ---- */

const SYSTEM_PROMPT_PRESETS = [
  { id: "default", name: "既定", prompt: "" },
  { id: "translate", name: "翻訳",
    prompt: "あなたは翻訳者です。入力文を自然な日本語に翻訳してください。" +
      "入力が日本語の場合は英語に翻訳してください。" +
      "翻訳結果だけを出力し、説明や注釈を付けないでください。" },
  { id: "code", name: "コード",
    prompt: "あなたは熟練のプログラマーです。コードの質問には動作する" +
      "コード例と簡潔な説明で答えてください。言語や前提が不明な場合は、" +
      "最も一般的だと考えられる前提を明示してください。" },
  { id: "summary", name: "要約",
    prompt: "あなたは要約の専門家です。入力文の要点を箇条書きで簡潔に" +
      "まとめ、重要な数値・固有名詞・結論は落とさないでください。" },
];

const PARAM_PRESETS = [
  { id: "balanced", name: "バランス（既定）",
    params: { temperature: 0.8, topP: 0.95, topK: 40,
              repetitionPenalty: 1.1, maxTokens: 1024 } },
  { id: "precise", name: "正確・決定的",
    params: { temperature: 0.2, topP: 0.9, topK: 20,
              repetitionPenalty: 1.05, maxTokens: 1024 } },
  { id: "creative", name: "創作",
    params: { temperature: 1.2, topP: 0.98, topK: 80,
              repetitionPenalty: 1.15, maxTokens: 2048 } },
  { id: "code", name: "コード",
    params: { temperature: 0.3, topP: 0.95, topK: 40,
              repetitionPenalty: 1.05, maxTokens: 2048 } },
];

function normalizeGenerationParams(input, fallback) {
  const base = fallback || PARAM_PRESETS[0].params;
  const src = input && typeof input === "object" ? input : {};
  const num = (value, fallbackValue) => {
    const parsed = Number(value);
    return Number.isFinite(parsed) ? parsed : fallbackValue;
  };
  const clamp = (value, min, max) => Math.min(max, Math.max(min, value));
  return {
    temperature: clamp(num(src.temperature, base.temperature), 0, 2),
    topP: clamp(num(src.topP, base.topP), 0, 1),
    topK: Math.max(0, Math.trunc(num(src.topK, base.topK))),
    repetitionPenalty: clamp(
      num(src.repetitionPenalty, base.repetitionPenalty), 0.5, 2),
    maxTokens: Math.max(1, Math.trunc(num(src.maxTokens, base.maxTokens))),
  };
}

function findPreset(presets, id) {
  if (!Array.isArray(presets) || !id) return null;
  return presets.find((preset) => preset && preset.id === id) || null;
}

// 選択中プリセットのプロンプト。未知ID・未保存カスタムは null。
function resolveSystemPresetPrompt(id, customPresets) {
  const preset = findPreset(SYSTEM_PROMPT_PRESETS, id) ||
    findPreset(customPresets, id);
  return preset ? String(preset.prompt || "") : null;
}

function resolveParamPreset(id, customPresets) {
  const preset = findPreset(PARAM_PRESETS, id) ||
    findPreset(customPresets, id);
  return preset ? normalizeGenerationParams(preset.params) : null;
}

/* ---- モデルごとの設定記憶 ---- */

// 現在の設定からモデル単位で覚える分だけを抜き出す。
function snapshotModelSettings(settings) {
  const s = settings && typeof settings === "object" ? settings : {};
  return {
    ...normalizeGenerationParams(s),
    reasoningEffort: ["none", "low", "medium", "high"]
      .includes(s.reasoningEffort) ? s.reasoningEffort : "medium",
    systemPresetId: typeof s.systemPresetId === "string"
      ? s.systemPresetId : "default",
    systemPrompt: typeof s.systemPrompt === "string" ? s.systemPrompt : "",
    paramPresetId: typeof s.paramPresetId === "string"
      ? s.paramPresetId : "",
  };
}

// 保存済みモデル設定を設定全体へ反映した新しいオブジェクトを返す。
function applyModelSettings(settings, saved) {
  const base = settings && typeof settings === "object" ? settings : {};
  if (!saved || typeof saved !== "object") return { ...base };
  return { ...base, ...snapshotModelSettings({ ...base, ...saved }) };
}

/* ---- tok/s 記録 ---- */

function updateModelStats(existing, sample) {
  const prev = existing && typeof existing === "object" ? existing : {};
  const tokPerSec = sample && Number(sample.tokPerSec);
  if (!Number.isFinite(tokPerSec) || tokPerSec <= 0) {
    return { ...prev };
  }
  const count = (typeof prev.count === "number" ? prev.count : 0) + 1;
  const avgTokPerSec = typeof prev.avgTokPerSec === "number"
    ? prev.avgTokPerSec + (tokPerSec - prev.avgTokPerSec) / count
    : tokPerSec;
  const next = {
    count,
    lastTokPerSec: tokPerSec,
    avgTokPerSec,
    lastTtftMs: typeof prev.lastTtftMs === "number" ? prev.lastTtftMs : null,
    avgTtftMs: typeof prev.avgTtftMs === "number" ? prev.avgTtftMs : null,
    ttftCount: typeof prev.ttftCount === "number" ? prev.ttftCount : 0,
  };
  const ttftMs = sample && Number(sample.ttftMs);
  if (Number.isFinite(ttftMs) && ttftMs > 0) {
    next.ttftCount += 1;
    next.lastTtftMs = ttftMs;
    next.avgTtftMs = next.avgTtftMs === null ? ttftMs
      : next.avgTtftMs + (ttftMs - next.avgTtftMs) / next.ttftCount;
  }
  return next;
}

function modelStatsLabel(stats) {
  if (!stats || typeof stats.lastTokPerSec !== "number") return "";
  const parts = ["直近 " + stats.lastTokPerSec.toFixed(1) + " tok/s"];
  if (typeof stats.avgTokPerSec === "number" && stats.count > 1) {
    parts.push("平均 " + stats.avgTokPerSec.toFixed(1) + " tok/s");
  }
  if (typeof stats.avgTtftMs === "number") {
    parts.push("TTFT平均 " + (stats.avgTtftMs / 1000).toFixed(1) + "s");
  }
  if (stats.count) parts.push(stats.count + "回");
  return parts.join(" · ");
}

/* ---- エクスポート / インポート ---- */

const EXPORT_FORMAT = "nexus.gui.conversations";

function buildExportJson(conversations, exportedAt) {
  const list = (Array.isArray(conversations) ? conversations
    : [conversations]).map(normalizeConversation).filter(Boolean);
  return JSON.stringify({
    format: EXPORT_FORMAT,
    version: 1,
    exportedAt: exportedAt || new Date().toISOString(),
    conversations: list,
  }, null, 2);
}

function buildAllExportMarkdown(conversations) {
  const list = sortConversations(
    (Array.isArray(conversations) ? conversations : [])
      .map(normalizeConversation).filter(Boolean));
  return list.map((conversation) => buildExportMarkdown(conversation))
    .join("\n---\n\n");
}

// GUI書き出しMarkdown（# タイトル / ## あなた / ## NEXUS）を読み戻す。
function parseMarkdownConversation(text) {
  const lines = String(text || "").split(/\r?\n/);
  let title = "";
  const messages = [];
  let current = null;
  const flush = () => {
    if (!current) return;
    let content = current.lines.join("\n").trim();
    let reasoning = "";
    content = content.replace(
      /<details><summary>思考過程<\/summary>([\s\S]*?)<\/details>/g,
      (_match, inner) => { reasoning = inner.trim(); return ""; })
      .trim();
    if (content || reasoning) {
      const message = { role: current.role, content };
      if (reasoning) message.reasoning = reasoning;
      messages.push(message);
    }
    current = null;
  };
  for (const line of lines) {
    const heading = line.match(/^##\s+(あなた|NEXUS|You|Assistant)\s*$/);
    if (heading) {
      flush();
      current = {
        role: heading[1] === "あなた" || heading[1] === "You"
          ? "user" : "assistant",
        lines: [],
      };
      continue;
    }
    if (!current && !title) {
      const titleMatch = line.match(/^#\s+(.+)$/);
      if (titleMatch) { title = titleMatch[1].trim(); continue; }
    }
    if (current) current.lines.push(line);
  }
  flush();
  if (messages.length === 0) return null;
  return { title, messages };
}

// インポートファイルの検証と変換。不正でも例外を投げず ok:false を返す。
// 対応: 本GUIのJSON書き出し / 会話配列 / 単一会話JSON / 書き出しMarkdown。
// IDは衝突回避のため常に振り直す。
function parseImportedConversations(text, makeId, now) {
  const fail = (error) => ({ ok: false, error, conversations: [] });
  if (typeof text !== "string" || !text.trim()) {
    return fail("ファイルが空です。");
  }
  const trimmed = text.trim();
  let rawList = null;
  if (trimmed.startsWith("{") || trimmed.startsWith("[")) {
    let parsed;
    try {
      parsed = JSON.parse(trimmed);
    } catch (_e) {
      return fail("JSONとして読み取れませんでした。");
    }
    if (Array.isArray(parsed)) rawList = parsed;
    else if (parsed && Array.isArray(parsed.conversations)) {
      rawList = parsed.conversations;
    } else if (parsed && Array.isArray(parsed.data)) rawList = parsed.data;
    else if (parsed && Array.isArray(parsed.messages)) rawList = [parsed];
    else return fail("会話データの形式ではありません。");
  } else {
    const markdown = parseMarkdownConversation(text);
    if (!markdown) {
      return fail("Markdown会話として読み取れませんでした" +
        "（## あなた / ## NEXUS の見出しが必要です）。");
    }
    rawList = [markdown];
  }
  const conversations = [];
  for (const raw of rawList) {
    const normalized = normalizeConversation(raw);
    if (!normalized || normalized.messages.length === 0) continue;
    conversations.push({
      ...normalized,
      id: makeId(),
      title: normalized.title ||
        (normalized.messages[0].content || "").slice(0, 40),
      createdAt: normalized.createdAt || now,
      updatedAt: normalized.updatedAt || now,
      importedFrom: "file",
    });
  }
  if (conversations.length === 0) {
    return fail("取り込める会話がありませんでした。");
  }
  return { ok: true, error: "", conversations };
}

/* ---- 添付ファイル判定 ---- */

const TEXT_ATTACHMENT_EXTENSIONS = new Set([
  "txt", "md", "markdown", "json", "jsonl", "csv", "tsv", "log",
  "js", "mjs", "cjs", "ts", "jsx", "tsx", "py", "rb", "php", "java",
  "c", "h", "cpp", "hpp", "cc", "cs", "rs", "go", "swift", "kt", "kts",
  "sh", "bash", "zsh", "ps1", "bat", "cmd", "html", "htm", "css", "scss",
  "xml", "yaml", "yml", "toml", "ini", "cfg", "conf", "env", "sql",
  "graphql", "vue", "svelte", "diff", "patch", "tex", "r", "lua", "pl",
  "hs", "ex", "exs", "erl", "scala", "clj", "dart", "groovy", "gradle",
  "gitignore", "dockerignore",
]);
const BINARY_ATTACHMENT_EXTENSIONS = new Set([
  "png", "jpg", "jpeg", "gif", "webp", "bmp", "ico", "svgz", "pdf",
  "zip", "gz", "tar", "7z", "rar", "exe", "dll", "so", "dylib", "bin",
  "gguf", "onnx", "pt", "pth", "safetensors", "mp3", "wav", "ogg",
  "mp4", "mov", "avi", "mkv", "doc", "docx", "xls", "xlsx", "ppt",
  "pptx", "odt", "class", "jar", "wasm",
]);
const TEXT_ATTACHMENT_BASENAMES = new Set([
  "makefile", "dockerfile", "readme", "license", "cmakelists.txt",
]);

function attachmentExtension(name) {
  const base = String(name || "").split(/[\\/]/).pop().toLowerCase();
  const dot = base.lastIndexOf(".");
  return dot > 0 ? base.slice(dot + 1) : "";
}

function isTextAttachment(name, mimeType) {
  const base = String(name || "").split(/[\\/]/).pop().toLowerCase();
  const ext = attachmentExtension(name);
  if (BINARY_ATTACHMENT_EXTENSIONS.has(ext)) return false;
  if (TEXT_ATTACHMENT_EXTENSIONS.has(ext) ||
      TEXT_ATTACHMENT_BASENAMES.has(base)) return true;
  const mime = String(mimeType || "").toLowerCase();
  return mime.startsWith("text/") ||
    mime === "application/json" || mime === "application/xml" ||
    mime === "application/javascript" || mime === "application/x-yaml";
}

function attachmentLanguage(name) {
  const ext = attachmentExtension(name);
  const aliases = { markdown: "md", htm: "html", cc: "cpp", kts: "kotlin",
    kt: "kotlin", ps1: "powershell", cmd: "bat", yml: "yaml" };
  if (aliases[ext]) return aliases[ext];
  return TEXT_ATTACHMENT_EXTENSIONS.has(ext) ? ext : "";
}

// NULや制御文字が多い内容はバイナリとみなす。
function looksBinaryText(content) {
  const sample = String(content || "").slice(0, 8192);
  if (sample.includes("\u0000")) return true;
  if (!sample) return false;
  let control = 0;
  for (const ch of sample) {
    const code = ch.codePointAt(0);
    if (code < 32 && ch !== "\n" && ch !== "\r" && ch !== "\t") {
      control += 1;
    }
  }
  return control / sample.length > 0.05;
}

// meta: {name, size, type}。理由付きで可否を返す。
function validateAttachment(meta, currentTotalBytes) {
  const file = meta && typeof meta === "object" ? meta : {};
  const size = typeof file.size === "number" ? file.size : 0;
  if (!isTextAttachment(file.name, file.type)) {
    return { ok: false,
      reason: "テキスト/コードファイルのみ添付できます" };
  }
  if (size > MAX_ATTACHMENT_BYTES) {
    return { ok: false, reason: "1ファイル " +
      formatBytes(MAX_ATTACHMENT_BYTES) + " までです" };
  }
  if ((currentTotalBytes || 0) + size > MAX_ATTACHMENT_TOTAL_BYTES) {
    return { ok: false, reason: "合計 " +
      formatBytes(MAX_ATTACHMENT_TOTAL_BYTES) + " までです" };
  }
  return { ok: true, reason: "" };
}

/* ---- サーバーパネル応答の正規化（契約の揺れを吸収） ---- */

function pickNumber(object, keys) {
  if (!object || typeof object !== "object") return null;
  for (const key of keys) {
    if (typeof object[key] === "number" &&
        Number.isFinite(object[key])) return object[key];
  }
  return null;
}

function formatUptime(seconds) {
  if (typeof seconds !== "number" || !Number.isFinite(seconds) ||
      seconds < 0) return "";
  const total = Math.floor(seconds);
  const days = Math.floor(total / 86400);
  const hours = Math.floor((total % 86400) / 3600);
  const minutes = Math.floor((total % 3600) / 60);
  if (days > 0) return days + "日" + hours + "時間";
  if (hours > 0) return hours + "時間" + minutes + "分";
  if (minutes > 0) return minutes + "分" + (total % 60) + "秒";
  return total + "秒";
}

function normalizeStatsPayload(payload) {
  if (!payload || typeof payload !== "object") return null;
  const rawModels = payload.models || payload.by_model ||
    payload.per_model || [];
  const entries = Array.isArray(rawModels)
    ? rawModels.map((entry) => [entry &&
        (entry.model || entry.name || entry.id), entry])
    : Object.entries(rawModels);
  const models = [];
  for (const [name, entry] of entries) {
    if (!name || !entry || typeof entry !== "object") continue;
    models.push({
      model: String(name),
      requests: pickNumber(entry,
        ["requests", "request_count", "count"]),
      totalTokens: pickNumber(entry,
        ["total_tokens", "tokens", "totalTokens"]),
      promptTokens: pickNumber(entry, ["prompt_tokens", "promptTokens"]),
      completionTokens: pickNumber(entry,
        ["completion_tokens", "completionTokens"]),
    });
  }
  return {
    totalTokens: pickNumber(payload,
      ["total_tokens", "tokens_total", "totalTokens", "tokens"]),
    totalRequests: pickNumber(payload,
      ["total_requests", "requests", "request_count", "totalRequests"]),
    uptimeSeconds: pickNumber(payload,
      ["uptime_seconds", "uptimeSeconds", "uptime"]),
    models,
  };
}

function normalizeLanPayload(payload) {
  if (!payload || typeof payload !== "object") return null;
  const urls = [];
  for (const key of ["url", "access_url", "lan_url"]) {
    if (typeof payload[key] === "string" && payload[key]) {
      urls.push(payload[key]);
    }
  }
  if (Array.isArray(payload.urls)) {
    for (const url of payload.urls) {
      if (typeof url === "string" && url && !urls.includes(url)) {
        urls.push(url);
      }
    }
  }
  return {
    enabled: Boolean(payload.enabled),
    urls,
    apiKeyRequired: Boolean(payload.api_key_required ??
      payload.requires_api_key ?? payload.apiKeyRequired),
    host: typeof payload.host === "string" ? payload.host : "",
    port: pickNumber(payload, ["port"]),
  };
}

function normalizeMcpStatus(payload) {
  if (!payload || typeof payload !== "object") return null;
  const rawTools = payload.tools || payload.tool_list || [];
  const tools = [];
  if (Array.isArray(rawTools)) {
    for (const tool of rawTools) {
      if (typeof tool === "string") tools.push({ name: tool, description: "" });
      else if (tool && typeof tool === "object" && tool.name) {
        tools.push({ name: String(tool.name),
          description: String(tool.description || "") });
      }
    }
  }
  return {
    enabled: Boolean(payload.enabled),
    allowChat: Boolean(payload.allow_chat ?? payload.allowChat),
    running: Boolean(payload.running ?? payload.enabled),
    tools,
    error: typeof payload.error === "string" ? payload.error : "",
  };
}

function normalizeBackupList(payload) {
  const raw = Array.isArray(payload) ? payload
    : (payload && (payload.data || payload.backups || payload.items));
  if (!Array.isArray(raw)) return null;
  const backups = [];
  for (const entry of raw) {
    if (typeof entry === "string") {
      backups.push({ name: entry, createdAt: "", sizeBytes: null });
    } else if (entry && typeof entry === "object") {
      const name = entry.name || entry.file || entry.path || entry.id;
      if (!name) continue;
      backups.push({
        name: String(name),
        createdAt: String(entry.created_at || entry.createdAt ||
          entry.created || ""),
        sizeBytes: pickNumber(entry, ["size_bytes", "sizeBytes", "size"]),
      });
    }
  }
  return backups;
}

function catalogSupportLabel(model) {
  return model.runtime_supported ? "推論対応" : "閲覧のみ";
}

function modelIdFromPath(path) {
  const parts = String(path || "").split(/[\\/]/).filter(Boolean);
  return parts.length > 0 ? parts[parts.length - 1] : "";
}

/* 上部モデル選択欄の項目を組み立てる（純粋関数）。
   models は /v1/models（読み込み中/済み/失敗の最大1件）、
   installed は /v1/installed-models（未対応サーバーでは null）。
   インストール済みは全部入れ、未インストールのカタログは入れない。 */
function modelSelectEntries(models, installed, loadingId) {
  const current = (Array.isArray(models) ? models : [])
    .find((model) => model && model.id) || null;
  const entries = [];
  if (Array.isArray(installed)) {
    for (const file of installed) {
      if (!file || !file.file_name) continue;
      const status = loadingId && loadingId === file.file_name
        ? "loading"
        : (current && current.id === file.file_name
          ? (current.status || "") : "");
      const notes = [];
      if (status === "loaded") notes.push("使用中");
      else if (status === "loading") notes.push("読み込み中");
      else if (status === "error") notes.push("読み込み失敗");
      if (file.support === "unsupported") notes.push("推論未対応");
      else if (file.support === "unknown") notes.push("対応不明");
      else if (file.architecture === "gemma2" ||
               file.architecture === "phi3") notes.push("CPUのみ");
      entries.push({
        id: file.file_name,
        path: file.path || "",
        status,
        disabled: file.support === "unsupported",
        label: file.file_name +
          (notes.length > 0 ? "（" + notes.join("・") + "）" : ""),
      });
    }
  }
  if (loadingId && !entries.some((entry) => entry.id === loadingId)) {
    entries.unshift({
      id: loadingId,
      path: "",
      status: "loading",
      disabled: false,
      label: loadingId + "（読み込み中）",
    });
  }
  if (current && !entries.some((entry) => entry.id === current.id)) {
    const notes = [];
    if (current.status === "loaded") notes.push("使用中");
    else if (current.status === "loading") notes.push("読み込み中");
    else if (current.status === "error") notes.push("読み込み失敗");
    entries.unshift({
      id: current.id,
      path: "",
      status: current.status || "",
      disabled: false,
      label: current.id +
        (notes.length > 0 ? "（" + notes.join("・") + "）" : ""),
    });
  }
  return {
    entries,
    currentId: current ? current.id : "",
    currentStatus: current ? (current.status || "") : "",
  };
}

// ダウンロード進捗の表示用パーセント（サーバーの percent が無い場合の計算）。
function downloadPercent(status) {
  if (!status) return 0;
  if (typeof status.percent === "number") {
    return Math.max(0, Math.min(100, Math.round(status.percent)));
  }
  if (!status.total_bytes) return 0;
  return Math.max(0, Math.min(100,
    Math.round(status.bytes_downloaded * 100 / status.total_bytes)));
}

// 速度表示（例: 12.3 MiB/s）。不明なら空文字。
function downloadSpeedLabel(status) {
  if (!status || !(status.bytes_per_second > 0)) return "";
  return formatBytes(status.bytes_per_second) + "/s";
}

// 残り時間表示（例: 残り約3分20秒）。不明なら空文字。
function downloadEtaLabel(status) {
  if (!status || typeof status.eta_seconds !== "number" ||
      status.eta_seconds < 0) return "";
  const total = Math.round(status.eta_seconds);
  if (total < 60) return "残り約" + total + "秒";
  const minutes = Math.floor(total / 60);
  if (minutes < 60) return "残り約" + minutes + "分" + (total % 60) + "秒";
  return "残り約" + Math.floor(minutes / 60) + "時間" +
    (minutes % 60) + "分";
}

function isDownloadActive(status) {
  return Boolean(status) &&
    (status.state === "downloading" || status.state === "verifying");
}

/* ================= 状態 ================= */

const SETTINGS_KEY = "nexus.gui.settings.v1";
const UPDATE_DISMISSED_KEY = "nexus.gui.updateDismissedVersion.v1";
const UPDATE_PENDING_KEY = "nexus.gui.updatePending.v1";
const UPDATE_FAILURE_KEY = "nexus.gui.updateFailure.v1";
const CONVERSATIONS_KEY = "nexus.gui.conversations.v1";

const defaultSettings = {
  baseUrl: "",
  apiKey: "",
  temperature: 0.8,
  topP: 0.95,
  topK: 40,
  maxTokens: 1024,
  reasoningEffort: "medium",
  customParams: false,
  checkUpdates: true,
  systemPrompt: "",
  repetitionPenalty: 1.1,
  systemPresetId: "default",
  customSystemPresets: [],
  paramPresetId: "",
  customParamPresets: [],
  modelSettings: {},
  modelStats: {},
};

function loadSettings() {
  try {
    const raw = localStorage.getItem(SETTINGS_KEY);
    if (!raw) return { ...defaultSettings };
    return { ...defaultSettings, ...JSON.parse(raw) };
  } catch (_e) {
    return { ...defaultSettings };
  }
}

function loadConversations() {
  try {
    const raw = localStorage.getItem(CONVERSATIONS_KEY);
    const parsed = raw ? JSON.parse(raw) : [];
    if (!Array.isArray(parsed)) return [];
    // 旧形式も読めるよう正規化し、解釈できない要素だけ落とす。
    return parsed.map(normalizeConversation)
      .filter((conversation) => conversation && conversation.id);
  } catch (_e) {
    return [];
  }
}

const state = {
  settings: loadSettings(),
  conversations: loadConversations(),
  currentId: null,
  connected: false,
  connectionFailures: 0,
  bannerDismissed: false,
  lastConnectionError: "",
  statusRefreshInFlight: false,
  statusRefreshQueued: false,
  health: null,
  node: null,
  models: [],
  selectedModel: "",
  generating: false,
  abortController: null,
  loadPollTimer: null,
  loadingModelPath: "",
  loadingModelId: "",
  attachments: [],
  savedSessions: null,
  catalog: null,
  downloadSupported: false,
  downloads: {},
  downloadPollTimer: null,
  installed: null,
  preferences: null,
  updateChecked: false,
  updateVersion: "",
  updateApplying: false,
  updatePollTimer: null,
  conversationQuery: "",
  lastModelForSettings: "",
  stats: null,
  lan: null,
  mcp: null,
  backups: null,
};

function saveSettings() {
  localStorage.setItem(SETTINGS_KEY, JSON.stringify(state.settings));
}
function saveConversations() {
  localStorage.setItem(CONVERSATIONS_KEY, JSON.stringify(state.conversations));
}
function currentConversation() {
  return state.conversations.find((c) => c.id === state.currentId) || null;
}

/* ================= API ================= */

const LOOPBACK_HOSTS = new Set(["localhost", "127.0.0.1", "::1", "[::1]"]);

// 保存済みbaseUrlがこのページと実質同じサーバーを指す場合は空として扱う。
// localhost と 127.0.0.1 の食い違いは別オリジンになり、サーバー側に
// CORS許可が無いとブラウザが応答をブロックして「接続できません」が
// 残り続けるため、同一ポートのループバック同士は同一オリジンに寄せる。
function effectiveBaseUrl() {
  const raw = (state.settings.baseUrl || "").trim().replace(/\/+$/, "");
  if (!raw) return "";
  try {
    const url = new URL(raw);
    if (typeof location !== "undefined" &&
        (location.protocol === "http:" || location.protocol === "https:")) {
      if (url.origin === location.origin) return "";
      const pagePort = location.port ||
        (location.protocol === "https:" ? "443" : "80");
      const basePort = url.port || (url.protocol === "https:" ? "443" : "80");
      if (LOOPBACK_HOSTS.has(url.hostname) &&
          LOOPBACK_HOSTS.has(location.hostname) &&
          basePort === pagePort) {
        return "";
      }
    }
    return raw;
  } catch (_e) {
    return raw;
  }
}

function apiUrl(path) {
  return effectiveBaseUrl() + path;
}

// 応答が返ってきた時点でサーバー到達は確定しているので、
// チャット等が動いているのに未接続バナーが残る状態を即座に解消する。
function noteApiReachable() {
  state.lastApiSuccessAt = Date.now();
  state.connectionFailures = 0;
  state.bannerDismissed = false;
  if (!state.connected) {
    state.connected = true;
    if (els.connectionBanner) renderConnection(null);
  } else if (els.connectionBanner && !els.connectionBanner.hidden) {
    els.connectionBanner.hidden = true;
  }
}

async function apiFetch(path, options = {}) {
  const headers = { ...(options.headers || {}) };
  if (state.settings.apiKey) {
    headers["Authorization"] = "Bearer " + state.settings.apiKey;
  }
  const response = await fetch(apiUrl(path), { ...options, headers });
  // 401等でもサーバー自体には到達している（未接続ではない）
  noteApiReachable();
  return response;
}

// 状態確認用: ハングしたfetchが積み上がらないようタイムアウト付き。
async function apiJsonWithTimeout(path, timeoutMs) {
  const controller = new AbortController();
  const timer = setTimeout(() => controller.abort(), timeoutMs);
  try {
    return await apiJson(path, { signal: controller.signal });
  } finally {
    clearTimeout(timer);
  }
}

async function apiJson(path, options = {}) {
  const response = await apiFetch(path, options);
  const text = await response.text();
  let data = null;
  try { data = text ? JSON.parse(text) : null; } catch (_e) { /* 非JSON */ }
  if (!response.ok) {
    const message = (data && data.error && data.error.message) ||
      ("HTTP " + response.status);
    const error = new Error(message);
    error.status = response.status;
    throw error;
  }
  return data;
}

/* ================= DOM参照 ================= */

const $ = (id) => document.getElementById(id);
const els = {};

/* ================= 接続状態 ================= */

async function refreshStatus() {
  // 同時実行を直列化する。遅い古い確認が後から完了して
  // 新しい接続状態を上書きする（バナーが残る）競合を防ぐ。
  if (state.statusRefreshInFlight) {
    state.statusRefreshQueued = true;
    return state.connected;
  }
  state.statusRefreshInFlight = true;
  try {
    return await refreshStatusOnce();
  } finally {
    state.statusRefreshInFlight = false;
    if (state.statusRefreshQueued) {
      state.statusRefreshQueued = false;
      refreshStatus();
    }
  }
}

async function refreshStatusOnce() {
  let health = null;
  let connectionError = null;
  try {
    health = await apiJsonWithTimeout("/health", 4000);
  } catch (error) {
    connectionError = error;
    // 古い接続先設定が残っている場合の自己修復:
    // 設定先で失敗しても同一オリジンで応答すれば設定を空に戻す。
    if (effectiveBaseUrl() &&
        typeof location !== "undefined" &&
        (location.protocol === "http:" || location.protocol === "https:")) {
      try {
        const controller = new AbortController();
        const timer = setTimeout(() => controller.abort(), 4000);
        let response;
        try {
          response = await fetch(location.origin + "/health",
            { signal: controller.signal });
        } finally {
          clearTimeout(timer);
        }
        if (response.ok) {
          health = await response.json();
          connectionError = null;
          state.settings.baseUrl = "";
          saveSettings();
          if (els.setBaseUrl) els.setBaseUrl.value = "";
        }
      } catch (_e) { /* 同一オリジンも不達なら通常の未接続 */ }
    }
  }
  // ヒステリシス: チャット等のAPIが直近で成功している間は、
  // /health の一時的な失敗だけで未接続表示に戻さない。
  // （送信したら接続表示になった、という実報告への対策）
  const recentlyReachable = state.lastApiSuccessAt &&
    Date.now() - state.lastApiSuccessAt < 30000;
  if (health !== null) {
    state.health = health;
  }
  state.connected = health !== null || !!recentlyReachable;
  if (health !== null) {
    state.connectionFailures = 0;
    state.bannerDismissed = false;
    state.lastConnectionError = "";
  } else if (!recentlyReachable) {
    state.connectionFailures += 1;
    state.lastConnectionError =
      connectionError ? connectionError.message : "";
  }

  // 接続表示は後続APIの完了を待たず即座に反映する。以前は全API完了後に
  // 描画していたため、どれか1つがハングすると表示が永久に更新されず、
  // statusRefreshInFlight も詰まって定期確認が止まっていた。
  renderConnection(health !== null || recentlyReachable
    ? null : connectionError);

  if (state.connected) {
    // 後続APIは全てタイムアウト付き＋並行実行。1つ詰まっても
    // 他と次回の定期確認を巻き込まない。
    const secondary = async (path, apply, fallback) => {
      try {
        apply(await apiJsonWithTimeout(path, 5000));
      } catch (_e) {
        fallback();
      }
    };
    await Promise.all([
      secondary("/v1/models", (models) => {
        state.models = Array.isArray(models.data) ? models.data : [];
      }, () => { state.models = []; }),
      secondary("/v1/node", (node) => {
        state.node = node;
      }, () => { state.node = null; }),
      secondary("/v1/saved-conversations", (saved) => {
        state.savedSessions = Array.isArray(saved.data) ? saved.data : [];
      }, () => { state.savedSessions = null; }),
      secondary("/v1/catalog", (catalog) => {
        state.catalog = Array.isArray(catalog.data) ? catalog.data : [];
        state.downloadSupported = catalog.download_supported !== false;
        for (const model of state.catalog) {
          if (model.download) state.downloads[model.id] = model.download;
        }
        if (Object.values(state.downloads).some(isDownloadActive)) {
          startDownloadPolling();
        }
      }, () => { state.catalog = null; }),
      secondary("/v1/installed-models", (installed) => {
        state.installed = Array.isArray(installed.data) ? installed.data : [];
      }, () => { state.installed = null; }),
      secondary("/v1/preferences", (preferences) => {
        state.preferences = preferences;
      }, () => { state.preferences = null; }),
    ]);
  } else {
    state.models = [];
    state.node = null;
    state.savedSessions = null;
    state.catalog = null;
    state.installed = null;
    state.preferences = null;
  }

  renderModelSelect();
  syncReasoningControl();
  renderModelStatusCard();
  renderModelsView();
  renderInstalled();
  renderCatalog();
  renderSavedSessions();
  renderDashboard();
  renderEmptyState();
  if (state.connected) checkForUpdate();
  return state.connected;
}

/* 更新の試行記録。インストーラー起動後はサーバーが終了するため、
   失敗してもGUIに理由が残らない（初回の実機更新失敗がそうだった）。
   開始した更新と失敗理由をlocalStorageに残し、次回起動時に
   「完了しなかった」ことが分かる形で再表示する。 */
function saveUpdateRecord(key, record) {
  try { localStorage.setItem(key, JSON.stringify(record)); }
  catch (_e) { /* 保存できなくても更新自体は続ける */ }
}
function readUpdateRecord(key) {
  try {
    const parsed = JSON.parse(localStorage.getItem(key) || "null");
    return parsed && typeof parsed.version === "string" ? parsed : null;
  } catch (_e) {
    return null;
  }
}
function clearUpdateRecord(key) {
  try { localStorage.removeItem(key); } catch (_e) { /* 無視 */ }
}
// 開始した更新が今のバージョンから見てどうなったか。
// "incomplete": まだ新しい版になっていない＝前回は完了しなかった。
function pendingUpdateOutcome(pendingVersion, currentVersion) {
  if (!pendingVersion || !parseVersion(pendingVersion) ||
      !parseVersion(currentVersion)) {
    return "none";
  }
  return isNewerVersion(pendingVersion, currentVersion)
    ? "incomplete" : "done";
}

/* アップデート確認: GUI起動後、接続が取れた時点で一度だけGitHubの
   最新リリースを確認する。送信するのはGitHub APIへの通常リクエストのみで、
   設定「アップデートを確認する」で無効化できる。失敗時は静かに無視する。 */
async function checkForUpdate() {
  if (state.updateChecked || state.settings.checkUpdates === false) return;
  const current = state.health && state.health.version;
  if (!current || !parseVersion(current)) return;
  state.updateChecked = true;
  const pending = readUpdateRecord(UPDATE_PENDING_KEY);
  if (pending &&
      pendingUpdateOutcome(pending.version, current) === "done") {
    // 前回の更新が完了して新しい版で起動している。
    clearUpdateRecord(UPDATE_PENDING_KEY);
    clearUpdateRecord(UPDATE_FAILURE_KEY);
  }
  try {
    const response = await fetch(
      "https://api.github.com/repos/heru0729/NEXUS/releases/latest",
      { headers: { Accept: "application/vnd.github+json" },
        cache: "no-store" });
    if (!response.ok) return;
    const release = await response.json();
    const latest = String(release.tag_name || "").replace(/^v/, "");
    if (!isNewerVersion(latest, current)) return;
    let dismissed = "";
    try { dismissed = localStorage.getItem(UPDATE_DISMISSED_KEY) || ""; }
    catch (_e) { /* localStorage不可でも表示自体は続ける */ }
    const failure = readUpdateRecord(UPDATE_FAILURE_KEY);
    const incomplete = pending &&
      pendingUpdateOutcome(pending.version, current) === "incomplete";
    if (dismissed === latest && !incomplete &&
        !(failure && failure.version === latest)) return;
    state.updateVersion = latest;
    const url = typeof release.html_url === "string" &&
      release.html_url.startsWith(
        "https://github.com/heru0729/NEXUS/releases/")
      ? release.html_url
      : "https://github.com/heru0729/NEXUS/releases/latest";
    if (incomplete || (failure && failure.version === latest)) {
      els.updateBannerText.textContent =
        "前回の v" + latest + " への更新は完了しませんでした（現在 v" +
        current + "）" +
        (failure && failure.error ? "（" + failure.error + "）" : "") +
        "。もう一度試すか、リリースページから手動で更新できます。" +
        "詳細は %LOCALAPPDATA%\\NEXUS\\logs のログを確認してください。";
      els.updateBannerLink.hidden = false;
    } else {
      els.updateBannerText.textContent =
        "新しいバージョン v" + latest + " があります（現在 v" + current + "）。";
      els.updateBannerLink.hidden = true;
    }
    els.updateBannerLink.href = url;
    els.btnUpdateApply.disabled = false;
    els.btnUpdateApply.hidden = false;
    els.updateBanner.hidden = false;
  } catch (_e) {
    /* オフライン等。エラー表示はしない。 */
  }
}

/* アプリ内アップデート: ページを経由せず、サーバーが公式リリースの
   インストーラーをダウンロード・SHA-256検証してサイレント更新を
   起動する。完了後はトレイとGUIが自動で開き直す。失敗時はエラーと
   リリースページへのフォールバックリンクを表示する。 */
function updateProgressText(status) {
  const version = status.latest_version || state.updateVersion;
  switch (status.state) {
  case "checking":
    return "更新を確認しています…";
  case "downloading":
    return "v" + version + " をダウンロード中… " +
      (typeof status.percent === "number" ? status.percent : 0) + "%";
  case "verifying":
    return "ダウンロードを検証しています…";
  case "launching":
  case "installing":
    return "インストーラーを起動しました。完了後に自動で開きます。";
  case "up_to_date":
    return "既に最新バージョンです。";
  case "failed":
    return "更新に失敗しました" +
      (status.error ? "（" + status.error + "）" : "") +
      "。リリースページから手動で更新できます。";
  default:
    return "";
  }
}

function renderUpdateStatus(status) {
  if (status.state === "failed") {
    saveUpdateRecord(UPDATE_FAILURE_KEY, {
      version: status.latest_version || state.updateVersion,
      error: status.error || "",
      at: Date.now(),
    });
    clearUpdateRecord(UPDATE_PENDING_KEY);
  } else if (status.state === "up_to_date") {
    clearUpdateRecord(UPDATE_PENDING_KEY);
    clearUpdateRecord(UPDATE_FAILURE_KEY);
  }
  const text = updateProgressText(status);
  if (text) els.updateBannerText.textContent = text;
  const active = status.active === true ||
    ["checking", "downloading", "verifying", "launching", "installing"]
      .includes(status.state);
  els.btnUpdateApply.disabled = active;
  els.btnUpdateApply.hidden =
    status.state === "installing" || status.state === "up_to_date";
  // リリースページは失敗時のフォールバックとしてだけ出す。
  els.updateBannerLink.hidden = status.state !== "failed";
  els.updateBanner.hidden = false;
  return active;
}

function stopUpdatePolling() {
  if (state.updatePollTimer !== null) {
    clearInterval(state.updatePollTimer);
    state.updatePollTimer = null;
  }
}

async function pollUpdateStatus() {
  try {
    const status = await apiJsonWithTimeout("/v1/update/status", 5000);
    const active = renderUpdateStatus(status);
    if (!active || status.state === "installing") {
      // installing 到達後はサーバーが終了し、インストーラーが
      // トレイ＋GUIを開き直す。ポーリングを続けると新サーバーの
      // idle 状態を拾ってボタンが復活してしまうため、ここで止める。
      stopUpdatePolling();
      if (status.state === "installing") {
        els.updateBannerText.textContent =
          "インストーラーを起動しました。完了後に自動で開きます。";
      } else {
        state.updateApplying = false;
      }
    }
  } catch (_e) {
    /* インストーラー起動後はサーバーが終了するため、接続断は
       「更新中」の正常な経過として扱い、表示を維持する。 */
    if (state.updateApplying) {
      els.updateBannerText.textContent =
        "更新中です。完了後に自動で開きます。";
      els.btnUpdateApply.hidden = true;
      els.updateBanner.hidden = false;
    }
  }
}

async function applyUpdate() {
  if (state.updateApplying) return;
  const version = state.updateVersion;
  const confirmed = window.confirm(
    "NEXUS を v" + version + " に更新します。\n" +
    "ダウンロードと検証のあと、アプリが再起動します。" +
    "会話やモデルは保持されます。よろしいですか？");
  if (!confirmed) return;
  state.updateApplying = true;
  els.btnUpdateApply.disabled = true;
  els.updateBannerLink.hidden = true;
  els.updateBannerText.textContent = "更新を開始しています…";
  try {
    const status = await apiJson("/v1/update/apply", { method: "POST" });
    // インストーラー起動後はサーバーが終了して結果を聞けなくなる
    // ため、開始した更新を先に記録しておく。次回起動時に
    // バージョンが上がっていなければ「完了しなかった」と分かる。
    saveUpdateRecord(UPDATE_PENDING_KEY,
      { version, at: Date.now() });
    clearUpdateRecord(UPDATE_FAILURE_KEY);
    renderUpdateStatus(status);
  } catch (error) {
    saveUpdateRecord(UPDATE_FAILURE_KEY,
      { version, error: error.message, at: Date.now() });
    state.updateApplying = false;
    els.btnUpdateApply.disabled = false;
    els.updateBannerText.textContent =
      "更新を開始できませんでした（" + error.message +
      "）。リリースページから手動で更新できます。";
    els.updateBannerLink.hidden = false;
    els.updateBanner.hidden = false;
    return;
  }
  stopUpdatePolling();
  state.updatePollTimer = setInterval(pollUpdateStatus, 1000);
  pollUpdateStatus();
}

function renderConnection(error) {
  const badge = els.connectionBadge;
  if (state.connected) {
    badge.textContent = "接続中" +
      (state.health && state.health.version
        ? " · v" + state.health.version : "");
    badge.className = "badge badge-ok";
    els.connectionBanner.hidden = true;
  } else {
    badge.textContent = "未接続";
    badge.className = "badge badge-error";
    // 一時的な失敗（起動直後・モデル読み込み中など）で騒がない:
    // 2回連続で失敗してから表示し、閉じたら次の成功まで再表示しない。
    els.connectionBanner.hidden =
      state.bannerDismissed || state.connectionFailures < 2;
    els.connectionBannerDetail.textContent =
      " 接続先: " + (effectiveBaseUrl() || location.origin) +
      (error ? "（" + error.message + "）" : "") +
      " nexus-server が起動しているか確認してください。";
  }
  els.settingsHealth.textContent = "サーバー状態: " + (state.connected
    ? "接続中（モデル" +
      (state.health && state.health.model_loaded
        ? "読み込み済み" : "未読み込み") + "）"
    : "未接続");
}

/* ================= モデル ================= */

/* モデルごとの設定記憶: 切替時に旧モデルの設定を保存し、
   新モデルの保存済み設定（推論レベル・生成パラメータ・
   システムプロンプト選択）を復元する。 */
function persistCurrentModelSettings() {
  const model = state.selectedModel || state.lastModelForSettings;
  if (!model) return;
  if (!state.settings.modelSettings ||
      typeof state.settings.modelSettings !== "object") {
    state.settings.modelSettings = {};
  }
  state.settings.modelSettings[model] =
    snapshotModelSettings(state.settings);
  saveSettings();
}

function noteSelectedModel(modelId) {
  const next = modelId || "";
  if (next === state.lastModelForSettings) return;
  const previous = state.lastModelForSettings;
  if (previous) {
    if (!state.settings.modelSettings ||
        typeof state.settings.modelSettings !== "object") {
      state.settings.modelSettings = {};
    }
    state.settings.modelSettings[previous] =
      snapshotModelSettings(state.settings);
  }
  state.lastModelForSettings = next;
  const saved = next && state.settings.modelSettings
    ? state.settings.modelSettings[next] : null;
  if (saved) {
    state.settings = applyModelSettings(state.settings, saved);
    syncReasoningControl();
    if (els.settingsModal && !els.settingsModal.hidden) {
      fillSettingsForm();
    }
  }
  saveSettings();
}

function renderModelSelect() {
  const select = els.modelSelect;
  if (!select) return;
  select.innerHTML = "";
  const addPlaceholder = (text) => {
    const option = document.createElement("option");
    option.value = "";
    option.textContent = text;
    select.appendChild(option);
    return option;
  };
  if (!state.connected) {
    addPlaceholder("サーバー未接続");
    select.value = "";
    select.disabled = true;
    state.selectedModel = "";
    noteSelectedModel("");
    if (els.btnSend) { els.btnSend.disabled = false; els.btnSend.title = ""; }
    return;
  }
  const { entries, currentId, currentStatus } =
    modelSelectEntries(state.models, state.installed,
      state.loadingModelId);
  if (entries.length === 0) {
    addPlaceholder("モデル未読み込み");
    select.value = "";
    select.disabled = true;
    state.selectedModel = "";
    noteSelectedModel("");
    if (els.btnSend) { els.btnSend.disabled = false; els.btnSend.title = ""; }
    return;
  }
  // 読み込み済み/読み込み中のモデルが無いときは、選択を促す
  // プレースホルダを先頭に置く（選ぶとその場で読み込み開始）。
  const hasActive = currentStatus === "loaded" ||
    currentStatus === "loading" || Boolean(state.loadingModelPath);
  if (!hasActive) {
    addPlaceholder("モデル未読み込み（選択して読み込み）");
  }
  for (const entry of entries) {
    const option = document.createElement("option");
    option.value = entry.path ? "path:" + entry.path
      : "model:" + entry.id;
    option.textContent = entry.label;
    option.title = entry.path || entry.id;
    option.disabled = entry.disabled;
    select.appendChild(option);
  }
  const activeId = state.loadingModelId ||
    (hasActive ? currentId : "");
  const activeEntry = entries.find((entry) => entry.id === activeId);
  select.value = activeEntry
    ? (activeEntry.path ? "path:" + activeEntry.path
       : "model:" + activeEntry.id)
    : "";
  state.selectedModel = activeEntry ? activeEntry.id : "";
  noteSelectedModel(state.selectedModel);
  const statsLabel = modelStatsLabel(state.settings.modelStats &&
    state.settings.modelStats[state.selectedModel]);
  select.title = statsLabel
    ? state.selectedModel + "（" + statsLabel + "）"
    : (state.selectedModel || "");
  // 読み込み中・生成中は切り替えを受け付けない。
  const loading = Boolean(state.loadingModelPath) ||
    currentStatus === "loading";
  select.disabled = loading || state.generating;
  if (els.btnSend) {
    els.btnSend.disabled = loading;
    els.btnSend.title = loading ? "モデル読み込み中です" : "";
  }
}

function renderModelStatusCard() {
  const body = els.modelStatusBody;
  if (!state.connected) {
    const target = effectiveBaseUrl() ||
      (typeof location !== "undefined" ? location.origin : "");
    body.innerHTML = "<span class='muted'>サーバー未接続</span>" +
      (target
        ? "<br><span class='muted'>接続先: " + escapeHtml(target) +
          "</span>"
        : "") +
      (state.lastConnectionError
        ? "<br><span class='muted'>" +
          escapeHtml(state.lastConnectionError) + "</span>"
        : "");
    return;
  }
  const node = state.node;
  if (!node || !node.model_loaded) {
    body.innerHTML = "<span class='muted'>モデル未読み込み</span>" +
      (node && node.model_state
        ? "<br><span class='muted'>状態: " + escapeHtml(node.model_state) +
          "</span>" : "");
    return;
  }
  const lines = [];
  lines.push(escapeHtml(node.model || state.selectedModel || ""));
  const sub = [];
  if (node.backend) sub.push(escapeHtml(node.backend));
  if (node.context_length) {
    sub.push("ctx " + node.context_length.toLocaleString());
  }
  if (typeof node.gpu_layers === "number") {
    sub.push("GPU " + node.gpu_layers + "層");
  }
  if (sub.length > 0) {
    lines.push("<span class='muted'>" + sub.join(" · ") + "</span>");
  }
  const statsLabel = modelStatsLabel(state.settings.modelStats &&
    state.settings.modelStats[node.model || state.selectedModel]);
  if (statsLabel) {
    lines.push("<span class='muted'>" + escapeHtml(statsLabel) +
      "</span>");
  }
  body.innerHTML = lines.join("<br>");
}

function renderModelsView() {
  const container = els.modelsList;
  container.innerHTML = "";
  if (!state.connected) {
    container.innerHTML =
      "<div class='card'><p class='card-note'>サーバーに接続できていないため、モデル情報を取得できません。</p></div>";
    return;
  }
  if (state.models.length === 0) {
    container.innerHTML =
      "<div class='card'><p class='card-note'>現在読み込まれているモデルはありません。下のカタログからダウンロードするか、インストール済みモデルを読み込んでください。</p></div>";
    return;
  }
  for (const model of state.models) {
    const card = document.createElement("div");
    card.className = "card";
    const node = state.node;
    const meta = [];
    if (model.status) meta.push("状態: " + model.status);
    const cardStats = modelStatsLabel(state.settings.modelStats &&
      state.settings.modelStats[model.id]);
    if (cardStats) meta.push(cardStats);
    if (node && node.model === model.id) {
      if (node.backend) meta.push("バックエンド: " + node.backend);
      if (node.context_length) {
        meta.push("コンテキスト: " + node.context_length.toLocaleString());
      }
      if (typeof node.kv_cache_bytes === "number") {
        meta.push("KVキャッシュ: " + formatBytes(node.kv_cache_bytes));
      }
    }
    card.innerHTML =
      "<div class='model-row'>" +
      "<span class='model-id'>" + escapeHtml(model.id) + "</span>" +
      "<span class='model-meta'>" + escapeHtml(meta.join(" · ")) + "</span>" +
      "<span class='topbar-spacer'></span>" +
      "</div>";
    if (model.status === "loaded") {
      const unload = document.createElement("button");
      unload.className = "ghost-btn";
      unload.textContent = "アンロード";
      unload.addEventListener("click", unloadModel);
      card.querySelector(".model-row").appendChild(unload);
    }
    container.appendChild(card);
  }
}

async function loadModel() {
  const path = els.modelPathInput.value.trim();
  if (!path) {
    els.modelLoadStatus.textContent = "GGUFファイルのパスを入力してください。";
    return;
  }
  await loadModelByPath(path);
}

async function loadModelByPath(path) {
  if (!path || state.loadingModelPath) return;
  els.modelPathInput.value = path;
  els.btnModelLoad.disabled = true;
  els.modelLoadStatus.textContent = "読み込みを開始しています…";
  state.loadingModelPath = path;
  state.loadingModelId = modelIdFromPath(path);
  state.selectedModel = state.loadingModelId;
  renderModelSelect();
  try {
    const result = await apiJson("/v1/models/load", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ path }),
    });
    if (result && result.id) state.loadingModelId = result.id;
    els.btnModelCancel.hidden = false;
    renderModelSelect();
    pollModelStatus(result.id);
  } catch (error) {
    state.loadingModelPath = "";
    state.loadingModelId = "";
    els.modelLoadStatus.textContent = "読み込み開始に失敗: " + error.message;
    els.btnModelLoad.disabled = false;
    await refreshStatus();
  }
}

function pollModelStatus(modelId) {
  clearInterval(state.loadPollTimer);
  const finishLoad = () => {
    clearInterval(state.loadPollTimer);
    state.loadingModelPath = "";
    state.loadingModelId = "";
    els.btnModelCancel.hidden = true;
    els.btnModelLoad.disabled = false;
  };
  state.loadPollTimer = setInterval(async () => {
    try {
      const status = await apiJson(
        "/v1/models/" + encodeURIComponent(modelId) + "/status");
      if (status.loaded) {
        finishLoad();
        els.modelLoadStatus.textContent = "読み込み完了: " + status.id +
          (status.backend ? "（" + status.backend + "）" : "");
        await refreshStatus();
      } else if (status.state === "error") {
        finishLoad();
        els.modelLoadStatus.textContent =
          "読み込み失敗: " + (status.error || "不明なエラー");
        await refreshStatus();
      } else if (status.state === "unloaded") {
        finishLoad();
        els.modelLoadStatus.textContent = "読み込みをキャンセルしました。";
        await refreshStatus();
      } else {
        els.modelLoadStatus.textContent = "読み込み中… " +
          (status.progress || status.state || "") +
          (typeof status.elapsed_ms === "number"
            ? "（" + (status.elapsed_ms / 1000).toFixed(1) + "秒）" : "");
        renderModelSelect();
      }
    } catch (error) {
      finishLoad();
      els.modelLoadStatus.textContent = "状態取得に失敗: " + error.message;
      await refreshStatus();
    }
  }, 800);
}

async function cancelModelLoad() {
  try {
    await apiJson("/v1/models/load/cancel", { method: "POST" });
    els.modelLoadStatus.textContent = "キャンセルを要求しました。";
  } catch (error) {
    els.modelLoadStatus.textContent = "キャンセル失敗: " + error.message;
  }
}

async function unloadModel() {
  try {
    await apiJson("/v1/models/unload", { method: "POST" });
    await refreshStatus();
  } catch (error) {
    els.modelLoadStatus.textContent = "アンロード失敗: " + error.message;
  }
}


/* ================= 保存済み会話 ================= */

function renderSavedSessions() {
  const list = els.savedList;
  if (!list) return;
  list.innerHTML = "";
  // 保存済み会話がある場合だけセクション自体を表示する
  if (!state.connected || !state.savedSessions ||
      state.savedSessions.length === 0) {
    els.savedSection.hidden = true;
    return;
  }
  els.savedSection.hidden = false;
  els.savedNote.textContent =
    "取り込むと会話履歴に追加されます（元のファイルは変更されません）。";
  for (const session of state.savedSessions) {
    const item = document.createElement("li");
    item.className = "conversation-item saved-item";
    const title = document.createElement("span");
    title.className = "conversation-title";
    title.textContent = session.name +
      (session.is_last_chat ? "（last-chat）" : "");
    title.title = session.file +
      (session.created ? " · " + session.created : "") +
      (typeof session.message_count === "number"
        ? " · " + session.message_count + "件" : "");
    const importBtn = document.createElement("button");
    importBtn.className = "ghost-btn saved-import-btn";
    importBtn.textContent = session.too_large ? "大きすぎます" : "取り込む";
    importBtn.disabled = Boolean(session.too_large);
    importBtn.addEventListener("click", () => importSavedSession(session));
    item.append(title, importBtn);
    list.appendChild(item);
  }
}

async function importSavedSession(session) {
  try {
    const payload = await apiJson(
      "/v1/saved-conversations/" + encodeURIComponent(session.file));
    const conversation = savedImportConversation(payload, newId(), Date.now());
    state.conversations.push(conversation);
    state.currentId = conversation.id;
    saveConversations();
    renderConversationList();
    renderMessages();
    switchView("chat");
  } catch (error) {
    els.savedNote.textContent = "取り込みに失敗: " + error.message;
  }
}

async function deleteAllSavedSessions() {
  const count = state.savedSessions ? state.savedSessions.length : 0;
  if (count === 0) return;
  if (!confirm("保存済み会話 " + count + " 件をすべて削除します。\n" +
      "元に戻せません。よろしいですか？")) {
    return;
  }
  els.btnSavedDeleteAll.disabled = true;
  try {
    const result = await apiJson("/v1/saved-conversations",
      { method: "DELETE" });
    state.savedSessions = [];
    renderSavedSessions();
    const deleted = typeof result.deleted === "number"
      ? result.deleted : count;
    alert("保存済み会話を " + deleted + " 件削除しました。" +
      (result.failed
        ? "\n（" + result.failed + " 件は削除できませんでした）" : ""));
  } catch (error) {
    els.savedNote.textContent = "全削除に失敗: " + error.message;
  } finally {
    els.btnSavedDeleteAll.disabled = false;
  }
}

/* ================= カタログ ================= */

function renderInstalled() {
  const container = els.installedList;
  if (!container) return;
  container.innerHTML = "";
  if (!state.connected || state.installed === null) {
    container.innerHTML = "<p class='card-note'>" +
      (state.connected
        ? "このサーバーはインストール済み一覧APIに対応していません。"
        : "サーバー未接続のため一覧を取得できません。") + "</p>";
    return;
  }
  if (state.installed.length === 0) {
    container.innerHTML =
      "<p class='card-note'>まだモデルがありません。下のカタログからダウンロードしてください（おすすめは Qwen2.5-7B-Instruct）。</p>";
    return;
  }
  for (const file of state.installed) {
    const row = document.createElement("div");
    row.className = "catalog-row";
    const supportLabel = file.support === "supported" ? "推論対応"
      : file.support === "unsupported" ? "閲覧のみ" : "対応不明";
    const meta = [formatBytes(file.size_bytes),
      file.architecture ? "arch: " + file.architecture : "",
      modelStatsLabel(state.settings.modelStats &&
        state.settings.modelStats[file.file_name])]
      .filter(Boolean).join(" · ");
    row.innerHTML =
      "<div class='catalog-main'>" +
      "<span class='model-id'>" + escapeHtml(file.file_name) + "</span>" +
      "<span class='badge " +
      (file.support === "supported" ? "badge-ok" : "badge-unknown") + "'>" +
      supportLabel + "</span></div>" +
      "<div class='model-meta'>" + escapeHtml(meta) + "</div>";
    const actions = document.createElement("div");
    actions.className = "catalog-actions";
    const load = document.createElement("button");
    load.className = "primary-btn";
    load.textContent = "読み込む";
    load.disabled = file.support === "unsupported";
    if (load.disabled) {
      load.title = "このアーキテクチャは推論未実装です";
    }
    load.addEventListener("click", () => loadModelByPath(file.path));
    actions.appendChild(load);
    row.appendChild(actions);
    container.appendChild(row);
  }
}

async function startDownload(model) {
  try {
    const status = await apiJson(
      "/v1/catalog/" + encodeURIComponent(model.id) + "/download",
      { method: "POST" });
    state.downloads[model.id] = status;
    renderCatalog();
    if (isDownloadActive(status)) {
      startDownloadPolling();
    } else {
      await refreshStatus();
    }
  } catch (error) {
    state.downloads[model.id] = {
      id: model.id, state: "failed", error: error.message,
      bytes_downloaded: 0, total_bytes: model.file_size_bytes || 0,
    };
    renderCatalog();
  }
}

async function cancelDownload(model) {
  try {
    await apiJson(
      "/v1/catalog/" + encodeURIComponent(model.id) + "/download",
      { method: "DELETE" });
    startDownloadPolling();
  } catch (error) {
    const current = state.downloads[model.id] || {};
    state.downloads[model.id] = { ...current, error: error.message };
    renderCatalog();
  }
}

function startDownloadPolling() {
  if (state.downloadPollTimer) return;
  state.downloadPollTimer = setInterval(async () => {
    const activeIds = Object.keys(state.downloads)
      .filter((id) => isDownloadActive(state.downloads[id]));
    if (activeIds.length === 0) {
      clearInterval(state.downloadPollTimer);
      state.downloadPollTimer = null;
      return;
    }
    let finished = false;
    for (const id of activeIds) {
      try {
        const status = await apiJson(
          "/v1/catalog/" + encodeURIComponent(id) + "/download");
        state.downloads[id] = status;
        if (!isDownloadActive(status)) finished = true;
      } catch (_e) {
        finished = true;
      }
    }
    if (finished) {
      // 取得済み表示とインストール済み一覧を最新化する
      await refreshStatus();
    } else {
      renderCatalog();
    }
  }, 800);
}

function renderCatalog() {
  const container = els.catalogList;
  if (!container) return;
  container.innerHTML = "";
  if (!state.connected || state.catalog === null) {
    container.innerHTML = "<p class='card-note'>" +
      (state.connected
        ? "このサーバーはカタログAPIに対応していません。"
        : "サーバー未接続のためカタログを取得できません。") + "</p>";
    return;
  }
  const query = (els.catalogSearch.value || "").trim().toLowerCase();
  const entries = state.catalog.filter((model) => {
    if (!query) return true;
    return [model.id, model.name, model.developer, model.family,
      model.quantization, model.license]
      .some((field) => String(field || "").toLowerCase().includes(query));
  });
  if (entries.length === 0) {
    container.innerHTML = "<p class='card-note'>該当するモデルがありません。</p>";
    return;
  }
  const anyActive = Object.values(state.downloads).some(isDownloadActive);
  for (const model of entries) {
    const download = state.downloads[model.id] || model.download || null;
    const installed = Boolean(model.installed) ||
      (download && (download.state === "completed" ||
                    download.state === "already_installed"));
    const row = document.createElement("div");
    row.className = "catalog-row";
    const meta = [
      model.developer,
      model.parameters_billion ? model.parameters_billion + "B" : "",
      model.quantization,
      formatBytes(model.file_size_bytes),
      model.context_length
        ? "ctx " + model.context_length.toLocaleString() : "",
      model.license,
    ].filter(Boolean).join(" · ");
    row.innerHTML =
      "<div class='catalog-main'>" +
      "<span class='model-id'>" + escapeHtml(model.name) + "</span>" +
      (model.recommended
        ? "<span class='badge badge-recommended'>おすすめ</span>" : "") +
      "<span class='badge " +
      (model.runtime_supported ? "badge-ok" : "badge-unknown") + "'>" +
      catalogSupportLabel(model) + "</span>" +
      (installed ? "<span class='badge badge-ok'>取得済み</span>" : "") +
      "</div>" +
      "<div class='model-meta'>" + escapeHtml(meta) + "</div>" +
      "<div class='model-meta'>" + escapeHtml(model.runtime_status || "") +
      "</div>";

    const actions = document.createElement("div");
    actions.className = "catalog-actions";
    if (isDownloadActive(download)) {
      const percent = downloadPercent(download);
      const progress = document.createElement("div");
      progress.className = "download-progress";
      progress.innerHTML =
        "<div class='progress-track'><div class='progress-fill' " +
        "style='width:" + percent + "%'></div></div>" +
        "<span class='model-meta'>" +
        (download.state === "verifying" ? "SHA-256検証中… "
          : "ダウンロード中 " + percent + "%（" +
            formatBytes(download.bytes_downloaded) + " / " +
            formatBytes(download.total_bytes) + "）" +
            (downloadSpeedLabel(download)
              ? " " + downloadSpeedLabel(download) : "") +
            (downloadEtaLabel(download)
              ? "・" + downloadEtaLabel(download) : "") +
            (download.attempt > 1
              ? "・再試行 " + download.attempt + "回目" : "")) +
        "</span>";
      actions.appendChild(progress);
      const cancel = document.createElement("button");
      cancel.className = "ghost-btn";
      cancel.textContent = "キャンセル";
      cancel.addEventListener("click", () => cancelDownload(model));
      actions.appendChild(cancel);
    } else if (installed) {
      const path = (download && download.path) || model.installed_path;
      if (model.runtime_supported && path) {
        const load = document.createElement("button");
        load.className = "primary-btn";
        load.textContent = "読み込む";
        load.addEventListener("click", () => loadModelByPath(path));
        actions.appendChild(load);
      } else if (!model.runtime_supported) {
        const note = document.createElement("span");
        note.className = "model-meta";
        note.textContent = "取得済み（推論未実装のため読み込めません）";
        actions.appendChild(note);
      }
    } else if (state.downloadSupported) {
      const button = document.createElement("button");
      button.className = model.recommended ? "primary-btn" : "ghost-btn";
      button.textContent = (download && download.resumable
        ? "続きからダウンロード（残り " +
          formatBytes(Math.max(0, (model.file_size_bytes || 0) -
            (download.bytes_downloaded || 0))) + "）"
        : "ダウンロード（" + formatBytes(model.file_size_bytes) + "）");
      button.disabled = anyActive;
      if (anyActive) button.title = "他のモデルをダウンロード中です";
      button.addEventListener("click", () => startDownload(model));
      actions.appendChild(button);
      if (download && (download.state === "failed" ||
                       download.state === "cancelled")) {
        const note = document.createElement("span");
        note.className = "model-meta download-error";
        note.textContent = (download.state === "cancelled"
          ? "キャンセルしました" : "失敗: " + (download.error || "")) +
          (download.resumable ? "（途中まで保持済み、再開できます）" : "");
        actions.appendChild(note);
      }
    } else {
      const note = document.createElement("span");
      note.className = "model-meta";
      note.textContent =
        "この環境ではサーバー経由ダウンロード未対応です（配布元から取得してください）";
      actions.appendChild(note);
    }
    row.appendChild(actions);

    const links = document.createElement("div");
    links.className = "catalog-links";
    for (const [label, url] of [["配布元", model.source_url],
                                ["GGUFダウンロード", model.download_url]]) {
      if (!url) continue;
      const anchor = document.createElement("a");
      anchor.href = url;
      anchor.target = "_blank";
      anchor.rel = "noopener noreferrer";
      anchor.textContent = label;
      links.appendChild(anchor);
    }
    if (model.file_name) {
      const fileName = document.createElement("span");
      fileName.className = "model-meta";
      fileName.textContent = model.file_name;
      links.appendChild(fileName);
    }
    row.appendChild(links);
    container.appendChild(row);
  }
}

/* ================= ダッシュボード ================= */

function metricCard(label, value, sub) {
  const available = value !== null && value !== undefined && value !== "";
  return "<div class='metric-card'>" +
    "<div class='metric-label'>" + escapeHtml(label) + "</div>" +
    (available
      ? "<div class='metric-value'>" + escapeHtml(String(value)) + "</div>"
      : "<div class='metric-value metric-unavailable'>取得不可</div>") +
    (sub ? "<div class='metric-sub'>" + escapeHtml(sub) + "</div>" : "") +
    "</div>";
}

function renderDashboard() {
  const grid = els.dashboardGrid;
  if (!state.connected) {
    grid.innerHTML = metricCard("サーバー", null,
      "nexus-server に接続できていません");
    return;
  }
  const node = state.node || {};
  const health = state.health || {};
  const cards = [];
  cards.push(metricCard("サーバー状態",
    health.status === "ok" ? "稼働中" : health.status,
    health.version ? "Runtime v" + health.version : ""));
  cards.push(metricCard("モデル",
    node.model_loaded ? (node.model || state.selectedModel) : null,
    node.model_state ? "状態: " + node.model_state : ""));
  cards.push(metricCard("バックエンド", node.backend || null,
    typeof node.gpu_layers === "number"
      ? "GPUオフロード " + node.gpu_layers + "層" : ""));
  cards.push(metricCard("コンテキスト長",
    node.context_length ? node.context_length.toLocaleString() : null, ""));
  cards.push(metricCard("RAM 空き / 総量",
    (typeof node.ram_available_bytes === "number" &&
     typeof node.ram_total_bytes === "number")
      ? formatBytes(node.ram_available_bytes) + " / " +
        formatBytes(node.ram_total_bytes)
      : null, ""));
  const gpu = Array.isArray(node.gpus) && node.gpus.length > 0
    ? node.gpus[0] : null;
  cards.push(metricCard("GPU", gpu ? gpu.name : null,
    gpu && typeof gpu.vram_bytes === "number"
      ? "VRAM " + formatBytes(gpu.vram_bytes) : ""));
  cards.push(metricCard("KVキャッシュ",
    typeof node.kv_cache_bytes === "number"
      ? formatBytes(node.kv_cache_bytes) : null,
    typeof node.gpu_kv_pages_used === "number"
      ? "GPUページ使用 " + node.gpu_kv_pages_used + " / " +
        (node.gpu_kv_pages_allocated ?? "?") : ""));
  cards.push(metricCard("生成キュー",
    typeof node.generation_active === "number"
      ? "実行中 " + node.generation_active + " · 待機 " +
        (node.generation_waiters ?? 0)
      : null,
    typeof node.generation_completed === "number"
      ? "完了 " + node.generation_completed + " · 拒否 " +
        (node.generation_rejected ?? 0) : ""));
  cards.push(metricCard("セッション保存",
    node.session_persistence
      ? (node.session_persistence === "file" ? "ファイル" : "メモリ内")
      : null,
    node.session_store_error || ""));
  cards.push(metricCard("CPU使用率", null,
    "このAPIでは提供されていません"));
  grid.innerHTML = cards.join("");
}

/* ================= 会話 ================= */

function renderConversationList() {
  const list = els.conversationList;
  list.innerHTML = "";
  const sorted = filterConversations(state.conversations,
    state.conversationQuery);
  if (sorted.length === 0) {
    list.innerHTML = "<li class='conversation-empty'>" +
      (state.conversationQuery
        ? "検索に一致する会話がありません"
        : "まだ会話がありません") + "</li>";
    return;
  }
  for (const conversation of sorted) {
    const item = document.createElement("li");
    item.className = "conversation-item" +
      (conversation.id === state.currentId ? " is-active" : "") +
      (conversation.pinned ? " is-pinned" : "");
    const title = document.createElement("span");
    title.className = "conversation-title";
    title.textContent = (conversation.pinned ? "📌 " : "") +
      (conversation.title || "無題の会話");
    title.title = (conversation.title || "無題の会話") +
      "（ダブルクリックで名前変更）";
    title.addEventListener("dblclick", (event) => {
      event.stopPropagation();
      startRenamingConversation(item, title, conversation);
    });
    const pin = document.createElement("button");
    pin.className = "conversation-action";
    pin.textContent = conversation.pinned ? "📍" : "📌";
    pin.title = conversation.pinned ? "ピン留めを外す" : "ピン留めする";
    pin.setAttribute("aria-label", pin.title);
    pin.addEventListener("click", (event) => {
      event.stopPropagation();
      togglePinConversation(conversation.id);
    });
    const rename = document.createElement("button");
    rename.className = "conversation-action";
    rename.textContent = "✎";
    rename.title = "名前を変更";
    rename.setAttribute("aria-label", "会話の名前を変更");
    rename.addEventListener("click", (event) => {
      event.stopPropagation();
      startRenamingConversation(item, title, conversation);
    });
    const del = document.createElement("button");
    del.className = "conversation-delete";
    del.textContent = "✕";
    del.setAttribute("aria-label", "会話を削除");
    del.addEventListener("click", (event) => {
      event.stopPropagation();
      deleteConversation(conversation.id);
    });
    item.append(title, pin, rename, del);
    item.addEventListener("click", () => {
      state.currentId = conversation.id;
      renderConversationList();
      renderMessages();
      closeSidebar();
    });
    list.appendChild(item);
  }
}

function togglePinConversation(id) {
  const conversation = state.conversations.find((c) => c.id === id);
  if (!conversation) return;
  conversation.pinned = !conversation.pinned;
  saveConversations();
  renderConversationList();
}

// 会話タイトルのインライン編集。Enter/フォーカス外しで保存、
// Escでキャンセル。空文字では保存しない。
function startRenamingConversation(item, titleEl, conversation) {
  if (item.querySelector(".conversation-rename-input")) return;
  const input = document.createElement("input");
  input.className = "conversation-rename-input";
  input.type = "text";
  input.value = conversation.title || "";
  input.maxLength = 120;
  input.setAttribute("aria-label", "会話の名前");
  titleEl.replaceWith(input);
  let finished = false;
  const finish = (save) => {
    if (finished) return;
    finished = true;
    const nextTitle = save
      ? validateConversationTitle(input.value) : null;
    if (nextTitle) {
      conversation.title = nextTitle;
      conversation.titleCustom = true;
      saveConversations();
    }
    renderConversationList();
  };
  input.addEventListener("click", (event) => event.stopPropagation());
  input.addEventListener("keydown", (event) => {
    event.stopPropagation();
    if (event.key === "Enter" && !event.isComposing) {
      event.preventDefault();
      finish(true);
    } else if (event.key === "Escape") {
      event.preventDefault();
      finish(false);
    }
  });
  input.addEventListener("blur", () => finish(true));
  input.focus();
  input.select();
}

function newConversation() {
  const conversation = {
    id: newId(),
    title: "",
    titleCustom: false,
    pinned: false,
    createdAt: Date.now(),
    updatedAt: Date.now(),
    model: state.selectedModel || "",
    messages: [],
  };
  state.conversations.push(conversation);
  state.currentId = conversation.id;
  saveConversations();
  renderConversationList();
  renderMessages();
  closeSidebar();
  els.composerInput.focus();
}

function deleteConversation(id) {
  state.conversations = state.conversations.filter((c) => c.id !== id);
  if (state.currentId === id) state.currentId = null;
  saveConversations();
  renderConversationList();
  renderMessages();
}

function renderEmptyState() {
  const conversation = currentConversation();
  const empty = !conversation || conversation.messages.length === 0;
  els.emptyState.hidden = !empty;
  els.messageList.style.display = empty ? "none" : "";
  if (empty) {
    const noModel = state.connected && state.models.length === 0;
    els.emptyStateHint.textContent = !state.connected
      ? "まず nexus-server を起動してください。"
      : (noModel
        ? "モデルが読み込まれていません。上部のモデル選択欄からインストール済みモデルを選ぶか、カタログからダウンロードしてください（おすすめは Qwen2.5-7B-Instruct）。"
        : "");
    if (els.btnEmptyOpenModels) {
      els.btnEmptyOpenModels.hidden = !noModel;
    }
  }
}

// アシスタント応答の描画。思考過程は折りたたみに分離し、
// 生成中（閉じタグ未着）は開いた状態、完了後は閉じた状態で出す。
function renderAssistantContent(content, modelName, reasoning, thinkingOpen) {
  // サーバーが reasoning_content で分離して返した場合はそれを使う。
  // 旧サーバー/旧保存データでは本文中の </think> で分離する従来方式に
  // フォールバックする（ただし特殊トークンは本文に含まれないため、
  // 旧形式では境界が無く全文が思考扱いになることがある）。
  let thinking = "";
  let body = String(content || "");
  let open = Boolean(thinkingOpen);
  if (typeof reasoning === "string") {
    // サーバー分離済み（空文字 = 思考なし。推論レベル「なし」や
    // 非思考モデル）。空でもフォールバック分割に回すと、思考モデル名
    // の assumeThinking で本文全体が思考扱いになってしまうため、
    // 文字列が渡された時点で分離結果として確定させる。
    thinking = reasoning.trim();
    if (!thinking) return renderMarkdown(body);
  } else {
    const split = splitThinkContent(content, {
      assumeThinking: isReasoningModelName(modelName),
    });
    if (!split.hasThink || !split.thinking) {
      return renderMarkdown(split.body || body);
    }
    thinking = split.thinking;
    body = split.body;
    open = split.thinkingOpen;
  }
  const label = open ? "思考過程（生成中…）" : "思考過程";
  let html = "<details class='think-block'" +
    (open ? " open" : "") + ">" +
    "<summary>" + label + "</summary>" +
    "<div class='think-body'>" + renderMarkdown(thinking) +
    "</div></details>";
  if (body) {
    html += "<div class='message-text'>" +
      renderMarkdown(body) + "</div>";
  }
  return html;
}

// コピー/返信引用の対象。思考過程は含めず本文のみ（本文が空なら全文）。
function messageCopyText(message) {
  if (!message || message.role !== "assistant" || message.error) {
    return message ? message.content : "";
  }
  if (typeof message.reasoning === "string") return message.content;
  const split = splitThinkContent(message.content);
  return split.body || message.content;
}

function quoteForReply(content) {
  return String(content || "")
    .split("\n")
    .map((line) => "> " + line)
    .join("\n") + "\n\n";
}

function messageActionButton(label, handler) {
  const button = document.createElement("button");
  button.className = "msg-action-btn";
  button.textContent = label;
  button.addEventListener("click", () => {
    if (state.generating) return;
    handler(button);
  });
  return button;
}

function deleteMessage(index) {
  const conversation = currentConversation();
  if (!conversation || state.generating) return;
  conversation.messages.splice(index, 1);
  conversation.updatedAt = Date.now();
  saveConversations();
  renderConversationList();
  renderMessages();
}

function replyToMessage(message) {
  const quote = quoteForReply(messageCopyText(message));
  const current = els.composerInput.value;
  els.composerInput.value = current && !current.endsWith("\n\n")
    ? current + "\n\n" + quote
    : current + quote;
  autoResizeComposer();
  els.composerInput.focus();
  els.composerInput.setSelectionRange(
    els.composerInput.value.length, els.composerInput.value.length);
}

// 編集保存時の会話切り捨て（純粋関数。Node単体確認用にexport）。
// 空文字・範囲外・ユーザーメッセージ以外は null を返し、保存しない。
function applyMessageEdit(messages, index, newContent) {
  const text = String(newContent == null ? "" : newContent).trim();
  if (!Array.isArray(messages) || !text) return null;
  if (typeof index !== "number" || index < 0 ||
      index >= messages.length) return null;
  if (!messages[index] || messages[index].role !== "user") return null;
  const next = messages.slice(0, index + 1);
  next[index] = { ...messages[index], content: text };
  return next;
}

// 編集: 保存するとそのメッセージ以降を切り捨て、編集後の内容で再生成する。
async function saveEditedMessage(index, newContent) {
  const conversation = currentConversation();
  if (!conversation || state.generating) return false;
  const next = applyMessageEdit(conversation.messages, index, newContent);
  if (!next) return false;
  conversation.messages = next;
  if (index === 0 && !conversation.titleCustom) {
    conversation.title = next[0].content.slice(0, 40);
  }
  conversation.updatedAt = Date.now();
  saveConversations();
  renderConversationList();
  renderMessages();
  await runGeneration(conversation);
  return true;
}

// ユーザーメッセージをその場で編集可能にする（テキストエリア＋
// 保存/キャンセル）。キャンセルは再描画で元の表示に戻す。
function startEditingMessage(wrapper, body, meta, message, index) {
  if (state.generating) return;
  wrapper.classList.add("is-editing");
  if (meta) meta.hidden = true;
  body.textContent = "";

  const input = document.createElement("textarea");
  input.className = "message-edit-input";
  input.value = message.content;
  input.setAttribute("aria-label", "メッセージを編集");

  const actions = document.createElement("div");
  actions.className = "message-edit-actions";
  const cancelButton = document.createElement("button");
  cancelButton.className = "ghost-btn";
  cancelButton.textContent = "キャンセル";
  const saveButton = document.createElement("button");
  saveButton.className = "primary-btn";
  saveButton.textContent = "保存";
  actions.append(cancelButton, saveButton);
  body.append(input, actions);

  const syncSaveButton = () => {
    saveButton.disabled = !input.value.trim();
  };
  const autoResize = () => {
    input.style.height = "auto";
    input.style.height = input.scrollHeight + "px";
  };
  input.addEventListener("input", () => {
    syncSaveButton();
    autoResize();
  });
  cancelButton.addEventListener("click", () => renderMessages());
  const save = () => {
    if (state.generating || !input.value.trim()) return;
    saveEditedMessage(index, input.value);
  };
  saveButton.addEventListener("click", save);
  input.addEventListener("keydown", (event) => {
    if (event.key === "Escape") {
      event.preventDefault();
      renderMessages();
    } else if (event.key === "Enter" &&
        (event.ctrlKey || event.metaKey)) {
      event.preventDefault();
      save();
    }
  });

  syncSaveButton();
  autoResize();
  input.focus();
  input.setSelectionRange(input.value.length, input.value.length);
}

// 再生成: そのアシスタント応答以降を捨てて生成し直す。
async function regenerateMessage(index) {
  const conversation = currentConversation();
  if (!conversation || state.generating) return;
  conversation.messages = conversation.messages.slice(0, index);
  conversation.updatedAt = Date.now();
  saveConversations();
  renderMessages();
  await runGeneration(conversation);
}

function messageElement(message, index) {
  const wrapper = document.createElement("div");
  wrapper.className = "message message-" + message.role +
    (message.error ? " message-error" : "");
  const role = document.createElement("div");
  role.className = "message-role";
  role.textContent = message.role === "user" ? "あなた" : "NEXUS";
  const body = document.createElement("div");
  body.className = "message-body";
  if (message.role === "assistant") {
    const conversation = currentConversation();
    const modelName = state.selectedModel || state.loadingModelId ||
      (conversation && conversation.model) ||
      (state.node && state.node.model) || "";
    body.innerHTML = message.error
      ? renderMarkdown(message.content)
      : renderAssistantContent(message.content, modelName,
          message.reasoning, false);
  } else {
    body.textContent = message.content;
  }
  wrapper.append(role, body);

  const meta = document.createElement("div");
  meta.className = "message-meta message-actions";
  if (typeof index === "number") {
    if (message.role === "user") {
      meta.appendChild(messageActionButton("編集",
        () => startEditingMessage(wrapper, body, meta, message, index)));
    } else if (message.content) {
      meta.appendChild(messageActionButton("再生成",
        () => regenerateMessage(index)));
    }
    if (message.content) {
      meta.appendChild(messageActionButton("返信",
        () => replyToMessage(message)));
      meta.appendChild(messageActionButton("コピー", async (button) => {
        try {
          await navigator.clipboard.writeText(messageCopyText(message));
          button.textContent = "コピー済み";
          setTimeout(() => { button.textContent = "コピー"; }, 1500);
        } catch (_e) {
          button.textContent = "コピー失敗";
        }
      }));
    }
    meta.appendChild(messageActionButton("削除",
      () => deleteMessage(index)));
  }
  if (message.role === "assistant" && message.usage) {
    const stats = document.createElement("span");
    const parts = [];
    if (typeof message.usage.completion_tokens === "number") {
      parts.push(message.usage.completion_tokens + " tok");
    }
    if (typeof message.usage.prompt_tokens === "number") {
      parts.push("prompt " + message.usage.prompt_tokens + " tok");
    }
    const genStats = message.stats;
    if (genStats &&
        typeof genStats.generation_tokens_per_second === "number" &&
        genStats.generation_tokens_per_second > 0) {
      parts.push(genStats.generation_tokens_per_second.toFixed(1) +
                 " tok/s（生成）");
    } else if (message.elapsedMs && message.usage.completion_tokens) {
      const rate = message.usage.completion_tokens /
        (message.elapsedMs / 1000);
      parts.push(rate.toFixed(1) + " tok/s（実測）");
    }
    if (genStats && typeof genStats.ttft_ms === "number" &&
        genStats.ttft_ms > 0) {
      parts.push("初回 " + (genStats.ttft_ms / 1000).toFixed(1) + "s");
    }
    stats.textContent = parts.join(" · ");
    meta.appendChild(stats);
  }
  if (meta.childNodes.length > 0) wrapper.appendChild(meta);
  return wrapper;
}

function renderMessages() {
  const conversation = currentConversation();
  els.messageList.innerHTML = "";
  if (conversation) {
    conversation.messages.forEach((message, index) => {
      els.messageList.appendChild(messageElement(message, index));
    });
  }
  renderEmptyState();
  scrollToBottom();
}

function scrollToBottom() {
  els.messageScroll.scrollTop = els.messageScroll.scrollHeight;
}

/* ================= 生成 ================= */

async function sendMessage() {
  const typed = els.composerInput.value.trim();
  if ((!typed && state.attachments.length === 0) || state.generating ||
      state.loadingModelPath) return;
  const text = (typed || "添付ファイルの内容について説明してください。") +
    attachmentBlock(state.attachments);
  if (!currentConversation()) newConversation();
  const conversation = currentConversation();

  conversation.messages.push({ role: "user", content: text });
  if (!conversation.title) {
    conversation.title = text.slice(0, 40);
  }
  conversation.model = state.selectedModel || conversation.model;
  conversation.updatedAt = Date.now();
  saveConversations();
  els.composerInput.value = "";
  state.attachments = [];
  renderAttachmentChips();
  autoResizeComposer();
  renderConversationList();
  renderMessages();
  await runGeneration(conversation);
}

// 現在の会話履歴（末尾がユーザーメッセージ想定）に対して
// アシスタント応答を1つ生成する。送信・編集保存・再生成で共用。
async function runGeneration(conversation) {
  const assistantMessage = { role: "assistant", content: "",
    reasoning: "" };
  conversation.messages.push(assistantMessage);
  const element = messageElement(
    assistantMessage, conversation.messages.length - 1);
  element.querySelector(".message-body").classList.add("typing-caret");
  els.messageList.appendChild(element);
  renderEmptyState();
  scrollToBottom();

  const history = [];
  const systemPrompt = buildSystemPrompt(state.preferences,
    state.settings.systemPrompt,
    typeof navigator !== "undefined" ? navigator.language : "");
  if (systemPrompt) {
    history.push({ role: "system", content: systemPrompt });
  }
  for (const message of conversation.messages.slice(0, -1)) {
    if (!message.error) {
      // 思考過程は履歴に送り返さない（本文のみ）。コンテキスト節約と
      // 次ターンの汚染防止のため。
      const content = message.role === "assistant"
        ? messageCopyText(message) : message.content;
      if (content) history.push({ role: message.role, content });
    }
  }

  setGenerating(true);
  const startedAt = performance.now();
  const controller = new AbortController();
  state.abortController = controller;
  let usage = null;
  let nexusStats = null;
  let streamError = null;
  let aborted = false;

  try {
    const response = await apiFetch("/v1/chat/completions", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({
        model: state.selectedModel || undefined,
        messages: history,
        stream: true,
        temperature: state.settings.temperature,
        top_p: state.settings.topP,
        top_k: state.settings.topK,
        repetition_penalty: state.settings.repetitionPenalty,
        max_tokens: state.settings.maxTokens,
        reasoning_effort: state.settings.reasoningEffort || "medium",
      }),
      signal: controller.signal,
    });
    if (!response.ok || !response.body) {
      let message = "HTTP " + response.status;
      try {
        const data = await response.json();
        if (data && data.error && data.error.message) {
          message = data.error.message;
        }
      } catch (_e) { /* JSONでないエラー応答 */ }
      throw new Error(message);
    }
    const reader = response.body.getReader();
    const decoder = new TextDecoder();
    const parser = createSseParser();
    const bodyEl = element.querySelector(".message-body");
    const handleEvent = (data) => {
      if (data === "[DONE]") return;
      let chunk;
      try { chunk = JSON.parse(data); } catch (_e) { return; }
      if (chunk.error) {
        streamError = chunk.error.message || "生成エラー";
        return;
      }
      const choice = chunk.choices && chunk.choices[0];
      const delta = choice && choice.delta && choice.delta.content;
      const reasoningDelta = choice && choice.delta &&
        choice.delta.reasoning_content;
      if (delta || reasoningDelta) {
        if (reasoningDelta) assistantMessage.reasoning += reasoningDelta;
        if (delta) assistantMessage.content += delta;
        bodyEl.innerHTML = renderAssistantContent(
          assistantMessage.content,
          state.selectedModel || conversation.model || "",
          assistantMessage.reasoning,
          !assistantMessage.content);
        scrollToBottom();
      }
      if (chunk.usage) usage = chunk.usage;
      if (chunk.nexus) nexusStats = chunk.nexus;
    };
    for (;;) {
      const { done, value } = await reader.read();
      if (done) break;
      for (const event of parser.push(decoder.decode(value, { stream: true }))) {
        handleEvent(event);
      }
    }
    for (const event of parser.flush()) handleEvent(event);
    if (streamError) throw new Error(streamError);
  } catch (error) {
    if (error.name === "AbortError") {
      aborted = true;
    } else {
      assistantMessage.error = true;
      assistantMessage.content =
        (assistantMessage.content ? assistantMessage.content + "\n\n" : "") +
        "エラー: " + error.message +
        (state.connected ? "" : "（サーバー未接続）");
      refreshStatus();
    }
  } finally {
    assistantMessage.usage = usage;
    assistantMessage.stats = nexusStats;
    assistantMessage.elapsedMs = performance.now() - startedAt;
    if (!assistantMessage.error && !aborted) {
      const decodeRate = nexusStats &&
        typeof nexusStats.generation_tokens_per_second === "number" &&
        nexusStats.generation_tokens_per_second > 0
        ? nexusStats.generation_tokens_per_second
        : (usage && usage.completion_tokens &&
           assistantMessage.elapsedMs > 0
          ? usage.completion_tokens /
            (assistantMessage.elapsedMs / 1000) : 0);
      const modelKey = state.selectedModel || conversation.model;
      if (modelKey && decodeRate > 0) {
        if (!state.settings.modelStats ||
            typeof state.settings.modelStats !== "object") {
          state.settings.modelStats = {};
        }
        state.settings.modelStats[modelKey] = updateModelStats(
          state.settings.modelStats[modelKey],
          { tokPerSec: decodeRate,
            ttftMs: nexusStats ? nexusStats.ttft_ms : null });
        saveSettings();
        renderModelStatusCard();
      }
    }
    if (aborted && !assistantMessage.content) {
      assistantMessage.content = "（生成を停止しました）";
    }
    conversation.updatedAt = Date.now();
    saveConversations();
    setGenerating(false);
    state.abortController = null;
    renderMessages();
  }
}

function setGenerating(generating) {
  state.generating = generating;
  if (els.messageList) {
    els.messageList.classList.toggle("is-generating", generating);
  }
  els.btnSend.hidden = generating;
  els.btnStop.hidden = !generating;
  els.composerInput.disabled = generating;
  renderModelSelect();
}


/* ユーザー指定が無ければ既定プロンプトを使う。応答言語が auto 以外なら
   その言語指示を末尾に付ける（明示設定が最優先）。auto でカスタム
   プロンプトも無い場合は、ブラウザ言語が日本語のときだけ日本語固定の
   指示を追加する（小さいモデルが挨拶に他言語の訳を添える癖への対策。
   既定プロンプト自体は言語中立に保ち、海外ユーザーには影響しない）。 */
const JAPANESE_ONLY_INSTRUCTION =
  "必ず日本語だけで答え、翻訳や注釈を添えないでください。";

function isJapaneseLanguage(language) {
  return typeof language === "string" &&
    language.toLowerCase().startsWith("ja");
}

function buildSystemPrompt(prefs, customPrompt, browserLanguage) {
  const custom = (customPrompt || "").trim();
  let prompt = custom || (prefs && prefs.default_system_prompt) || "";
  if (prefs && prefs.response_language &&
      prefs.response_language !== "auto") {
    const language = (prefs.languages || [])
      .find((entry) => entry.code === prefs.response_language);
    if (language && language.instruction) {
      prompt = prompt ? prompt + "\n" + language.instruction
                      : language.instruction;
    }
  } else if (!custom && isJapaneseLanguage(browserLanguage)) {
    prompt = prompt ? prompt + "\n" + JAPANESE_ONLY_INSTRUCTION
                    : JAPANESE_ONLY_INSTRUCTION;
  }
  return prompt;
}

/* ================= ファイル添付 ================= */

function renderAttachmentChips() {
  const wrap = els.attachmentChips;
  wrap.innerHTML = "";
  wrap.hidden = state.attachments.length === 0;
  state.attachments.forEach((file, index) => {
    const chip = document.createElement("span");
    chip.className = "attachment-chip";
    chip.textContent = "📎 " + file.name +
      "（" + formatBytes(file.size) + "）";
    const remove = document.createElement("button");
    remove.className = "attachment-remove";
    remove.textContent = "✕";
    remove.setAttribute("aria-label", file.name + " の添付を外す");
    remove.addEventListener("click", () => {
      state.attachments.splice(index, 1);
      renderAttachmentChips();
    });
    chip.appendChild(remove);
    wrap.appendChild(chip);
  });
}

async function addAttachments(fileList) {
  for (const file of fileList) {
    const total = state.attachments.reduce((sum, f) => sum + f.size, 0);
    const verdict = validateAttachment(
      { name: file.name, size: file.size, type: file.type }, total);
    if (!verdict.ok) {
      alert(file.name + " は添付できません（" + verdict.reason + "）。");
      continue;
    }
    let content;
    try {
      content = await file.text();
    } catch (_e) {
      alert(file.name + " を読み取れませんでした。");
      continue;
    }
    if (looksBinaryText(content)) {
      alert(file.name + " はテキストファイルではないようです。");
      continue;
    }
    state.attachments.push({ name: file.name, size: file.size, content });
  }
  renderAttachmentChips();
}

/* ================= 会話の書き出し / 取り込み ================= */

function downloadTextFile(filename, content, mimeType) {
  const blob = new Blob([content], { type: mimeType });
  const anchor = document.createElement("a");
  anchor.href = URL.createObjectURL(blob);
  anchor.download = filename;
  anchor.click();
  setTimeout(() => URL.revokeObjectURL(anchor.href), 1000);
}

// 現在の会話を md / txt / json で書き出す。
function exportConversation(format) {
  const conversation = currentConversation();
  if (!conversation || conversation.messages.length === 0) {
    alert("書き出す会話がありません。");
    return;
  }
  const base = sanitizeFilename(conversation.title);
  if (format === "json") {
    downloadTextFile(base + ".json",
      buildExportJson([conversation]),
      "application/json;charset=utf-8");
  } else if (format === "md") {
    downloadTextFile(base + ".md", buildExportMarkdown(conversation),
      "text/markdown;charset=utf-8");
  } else {
    downloadTextFile(base + ".txt", buildExportText(conversation),
      "text/plain;charset=utf-8");
  }
}

// 全会話を md / json で書き出す。
function exportAllConversations(format) {
  if (state.conversations.length === 0) {
    alert("書き出す会話がありません。");
    return;
  }
  if (format === "json") {
    downloadTextFile("nexus-conversations.json",
      buildExportJson(state.conversations),
      "application/json;charset=utf-8");
  } else {
    downloadTextFile("nexus-conversations.md",
      buildAllExportMarkdown(state.conversations),
      "text/markdown;charset=utf-8");
  }
}

const MAX_IMPORT_BYTES = 10 * 1024 * 1024;

// ファイルから会話を取り込む。不正ファイルでは既存会話に触らない。
async function importConversationsFromFile(file) {
  if (!file) return;
  if (file.size > MAX_IMPORT_BYTES) {
    alert(file.name + " は大きすぎます（" +
      formatBytes(MAX_IMPORT_BYTES) + " まで）。");
    return;
  }
  let text;
  try {
    text = await file.text();
  } catch (_e) {
    alert(file.name + " を読み取れませんでした。");
    return;
  }
  const result = parseImportedConversations(text, newId, Date.now());
  if (!result.ok) {
    alert("取り込めませんでした: " + result.error);
    return;
  }
  state.conversations.push(...result.conversations);
  state.currentId = result.conversations[0].id;
  saveConversations();
  renderConversationList();
  renderMessages();
  switchView("chat");
  alert(result.conversations.length + " 件の会話を取り込みました。");
}

/* ================= 設定 ================= */

function paramFieldPairs() {
  return [
    [els.setTemperatureRange, els.setTemperature],
    [els.setTopPRange, els.setTopP],
    [els.setTopKRange, els.setTopK],
    [els.setRepetitionRange, els.setRepetition],
    [els.setMaxTokensRange, els.setMaxTokens],
  ];
}

// 数値入力の値をスライダー範囲に収めて反映する
// （範囲外のカスタム値は数値側にそのまま残る）
function syncParamRange(rangeEl, numberEl) {
  const value = Number(numberEl.value);
  if (!Number.isFinite(value)) return;
  rangeEl.value = Math.min(Number(rangeEl.max),
    Math.max(Number(rangeEl.min), value));
}

// カスタムONのときだけ数値の直接入力を有効にする
function applyCustomParamsMode() {
  const custom = els.setCustomParams.checked;
  for (const [, numberEl] of paramFieldPairs()) {
    numberEl.disabled = !custom;
  }
}

/* 推論レベルはチャット入力バーのセレクタで切り替える（ChatGPT風）。
   状態は state.settings.reasoningEffort に一元化し、localStorageへ
   即時保存する。設定画面側には置かない。 */
const REASONING_LEVELS = ["none", "low", "medium", "high"];
const REASONING_LABELS = {
  none: "なし", low: "低", medium: "中", high: "高",
};

function normalizedReasoningEffort(value) {
  return REASONING_LEVELS.includes(value) ? value : "medium";
}

function syncReasoningControl() {
  if (!els.btnReasoning || !els.reasoningMenu) return;
  const effort = normalizedReasoningEffort(state.settings.reasoningEffort);
  if (els.reasoningLabel) {
    els.reasoningLabel.textContent = REASONING_LABELS[effort];
  }
  for (const item of els.reasoningMenu.querySelectorAll("[data-effort]")) {
    const selected = item.dataset.effort === effort;
    item.classList.toggle("is-selected", selected);
    item.setAttribute("aria-checked", selected ? "true" : "false");
  }
  // 思考モデルでないときは控えめ表示（選択自体は可能で、次に
  // 思考モデルへ切り替えたときに効く）。
  const reasoningModel = isReasoningModelName(state.selectedModel || "");
  els.btnReasoning.classList.toggle("is-muted", !reasoningModel);
  els.btnReasoning.title = reasoningModel
    ? "推論レベル（思考の長さ）"
    : "推論レベル（思考モデルでのみ有効）";
}

function setReasoningEffort(value) {
  state.settings.reasoningEffort = normalizedReasoningEffort(value);
  saveSettings();
  persistCurrentModelSettings();
  syncReasoningControl();
}

function closeReasoningMenu() {
  if (!els.reasoningMenu || els.reasoningMenu.hidden) return;
  els.reasoningMenu.hidden = true;
  els.btnReasoning.setAttribute("aria-expanded", "false");
}

function buildPresetSelects() {
  const systemSelect = els.setSystemPreset;
  if (systemSelect) {
    systemSelect.innerHTML = "";
    const addOption = (value, label) => {
      const option = document.createElement("option");
      option.value = value;
      option.textContent = label;
      systemSelect.appendChild(option);
    };
    for (const preset of SYSTEM_PROMPT_PRESETS) {
      addOption(preset.id, preset.name);
    }
    for (const preset of state.settings.customSystemPresets || []) {
      addOption(preset.id, "カスタム: " + preset.name);
    }
    addOption("__unsaved__", "カスタム（未保存）");
    const currentId = state.settings.systemPresetId || "default";
    systemSelect.value =
      resolveSystemPresetPrompt(currentId,
        state.settings.customSystemPresets) !== null
        ? currentId
        : (state.settings.systemPrompt ? "__unsaved__" : "default");
  }
  const paramSelect = els.setParamPreset;
  if (paramSelect) {
    paramSelect.innerHTML = "";
    const addOption = (value, label) => {
      const option = document.createElement("option");
      option.value = value;
      option.textContent = label;
      paramSelect.appendChild(option);
    };
    addOption("", "現在の設定（プリセット未選択）");
    for (const preset of PARAM_PRESETS) addOption(preset.id, preset.name);
    for (const preset of state.settings.customParamPresets || []) {
      addOption(preset.id, "カスタム: " + preset.name);
    }
    const currentId = state.settings.paramPresetId || "";
    paramSelect.value = resolveParamPreset(currentId,
      state.settings.customParamPresets) ? currentId : "";
  }
  syncPresetDeleteButtons();
}

function syncPresetDeleteButtons() {
  if (els.btnDeleteSystemPreset && els.setSystemPreset) {
    els.btnDeleteSystemPreset.disabled = !findPreset(
      state.settings.customSystemPresets, els.setSystemPreset.value);
  }
  if (els.btnDeleteParamPreset && els.setParamPreset) {
    els.btnDeleteParamPreset.disabled = !findPreset(
      state.settings.customParamPresets, els.setParamPreset.value);
  }
}

function readParamFields() {
  const number = (value, fallback) => {
    const parsed = Number(value);
    return Number.isFinite(parsed) ? parsed : fallback;
  };
  return normalizeGenerationParams({
    temperature: number(els.setTemperature.value,
      state.settings.temperature),
    topP: number(els.setTopP.value, state.settings.topP),
    topK: number(els.setTopK.value, state.settings.topK),
    repetitionPenalty: number(els.setRepetition.value,
      state.settings.repetitionPenalty),
    maxTokens: number(els.setMaxTokens.value,
      state.settings.maxTokens),
  }, snapshotModelSettings(state.settings));
}

function writeParamFields(params) {
  els.setTemperature.value = params.temperature;
  els.setTopP.value = params.topP;
  els.setTopK.value = params.topK;
  els.setRepetition.value = params.repetitionPenalty;
  els.setMaxTokens.value = params.maxTokens;
  for (const [rangeEl, numberEl] of paramFieldPairs()) {
    syncParamRange(rangeEl, numberEl);
  }
}

function onSystemPresetChange() {
  const prompt = resolveSystemPresetPrompt(els.setSystemPreset.value,
    state.settings.customSystemPresets);
  if (prompt !== null) els.setSystemPrompt.value = prompt;
  syncPresetDeleteButtons();
}

function onParamPresetChange() {
  const params = resolveParamPreset(els.setParamPreset.value,
    state.settings.customParamPresets);
  if (params) writeParamFields(params);
  syncPresetDeleteButtons();
}

function saveCustomSystemPreset() {
  const name = els.setSystemPresetName.value.trim();
  if (!name) {
    alert("プリセット名を入力してください。");
    return;
  }
  const preset = { id: "custom-" + newId(), name,
    prompt: els.setSystemPrompt.value };
  if (!Array.isArray(state.settings.customSystemPresets)) {
    state.settings.customSystemPresets = [];
  }
  state.settings.customSystemPresets.push(preset);
  state.settings.systemPresetId = preset.id;
  state.settings.systemPrompt = preset.prompt;
  saveSettings();
  persistCurrentModelSettings();
  els.setSystemPresetName.value = "";
  buildPresetSelects();
}

function deleteCustomSystemPreset() {
  const id = els.setSystemPreset.value;
  if (!findPreset(state.settings.customSystemPresets, id)) return;
  state.settings.customSystemPresets =
    state.settings.customSystemPresets.filter((preset) =>
      preset.id !== id);
  state.settings.systemPresetId = "default";
  state.settings.systemPrompt = "";
  els.setSystemPrompt.value = "";
  saveSettings();
  persistCurrentModelSettings();
  buildPresetSelects();
}

function saveCustomParamPreset() {
  const name = els.setParamPresetName.value.trim();
  if (!name) {
    alert("プリセット名を入力してください。");
    return;
  }
  const params = readParamFields();
  const preset = { id: "custom-" + newId(), name, params };
  if (!Array.isArray(state.settings.customParamPresets)) {
    state.settings.customParamPresets = [];
  }
  state.settings.customParamPresets.push(preset);
  Object.assign(state.settings, params);
  state.settings.paramPresetId = preset.id;
  saveSettings();
  persistCurrentModelSettings();
  els.setParamPresetName.value = "";
  buildPresetSelects();
}

function deleteCustomParamPreset() {
  const id = els.setParamPreset.value;
  if (!findPreset(state.settings.customParamPresets, id)) return;
  state.settings.customParamPresets =
    state.settings.customParamPresets.filter((preset) =>
      preset.id !== id);
  state.settings.paramPresetId = "";
  saveSettings();
  persistCurrentModelSettings();
  buildPresetSelects();
}

function fillSettingsForm() {
  const s = state.settings;
  els.setBaseUrl.value = s.baseUrl;
  els.setApiKey.value = s.apiKey;
  writeParamFields(normalizeGenerationParams(s,
    snapshotModelSettings(s)));
  els.setCustomParams.checked = Boolean(s.customParams);
  els.setCheckUpdates.checked = s.checkUpdates !== false;
  applyCustomParamsMode();
  els.setSystemPrompt.value = s.systemPrompt;
  buildPresetSelects();
  const select = els.setResponseLanguage;
  select.innerHTML = "";
  const prefs = state.preferences;
  if (prefs && Array.isArray(prefs.languages)) {
    for (const language of prefs.languages) {
      const option = document.createElement("option");
      option.value = language.code;
      option.textContent = language.label;
      select.appendChild(option);
    }
    select.value = prefs.response_language || "auto";
    select.disabled = false;
    els.settingsLanguageNote.textContent =
      "応答言語はサーバーの preferences.ini に保存されます。" +
      "その他はこのブラウザのlocalStorageに保存されます。";
  } else {
    const option = document.createElement("option");
    option.textContent = "サーバー未接続のため取得できません";
    select.appendChild(option);
    select.disabled = true;
  }
}

function openSettings() {
  fillSettingsForm();
  els.settingsModal.hidden = false;
  refreshServerPanels();
}

function closeSettings() {
  els.settingsModal.hidden = true;
}

async function saveSettingsFromForm() {
  const number = (value, fallback) => {
    const parsed = Number(value);
    return Number.isFinite(parsed) ? parsed : fallback;
  };
  state.settings = {
    ...state.settings,
    baseUrl: els.setBaseUrl.value.trim(),
    apiKey: els.setApiKey.value,
    temperature: Math.min(2, Math.max(0,
      number(els.setTemperature.value, defaultSettings.temperature))),
    topP: Math.min(1, Math.max(0,
      number(els.setTopP.value, defaultSettings.topP))),
    topK: Math.max(0,
      Math.trunc(number(els.setTopK.value, defaultSettings.topK))),
    repetitionPenalty: Math.min(2, Math.max(0.5,
      number(els.setRepetition.value,
        defaultSettings.repetitionPenalty))),
    systemPresetId: els.setSystemPreset.value,
    paramPresetId: els.setParamPreset.value,
    customParams: els.setCustomParams.checked,
    checkUpdates: els.setCheckUpdates.checked,
    maxTokens: Math.max(1,
      Math.trunc(number(els.setMaxTokens.value, defaultSettings.maxTokens))),
    // 推論レベルは入力バーのセレクタが管理するので現行値を保持する。
    reasoningEffort: normalizedReasoningEffort(
      state.settings.reasoningEffort),
    systemPrompt: els.setSystemPrompt.value,
  };
  saveSettings();
  persistCurrentModelSettings();
  const language = els.setResponseLanguage.value;
  if (!els.setResponseLanguage.disabled && state.preferences &&
      language && language !== state.preferences.response_language) {
    try {
      state.preferences = await apiJson("/v1/preferences", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ response_language: language }),
      });
    } catch (error) {
      alert("応答言語の保存に失敗: " + error.message);
    }
  }
  closeSettings();
  state.connectionFailures = 0;
  state.bannerDismissed = false;
  refreshStatus();
}


/* ================= サーバーパネル（統計・LAN・MCP・バックアップ） =================
   サーバー未実装（404等）でもGUIが壊れないよう、失敗時は各パネルに
   その旨を表示するだけにする。 */

function panelUnavailableText(error) {
  return state.connected
    ? "このサーバーでは未対応か、取得できませんでした（" +
      error.message + "）。サーバーを更新すると利用できます。"
    : "サーバー未接続のため取得できません。";
}

async function refreshServerPanels() {
  await Promise.all([
    refreshStatsPanel(), refreshLanPanel(),
    refreshMcpPanel(), refreshBackupPanel(),
  ]);
}

async function refreshStatsPanel() {
  const panel = els.statsPanel;
  if (!panel) return;
  try {
    const payload = await apiJsonWithTimeout("/v1/stats", 5000);
    state.stats = normalizeStatsPayload(payload);
    if (!state.stats) throw new Error("応答形式が不明です");
    const stats = state.stats;
    const lines = [];
    lines.push("総トークン: " +
      (stats.totalTokens === null ? "取得不可"
        : stats.totalTokens.toLocaleString()));
    lines.push("総リクエスト: " +
      (stats.totalRequests === null ? "取得不可"
        : stats.totalRequests.toLocaleString()));
    lines.push("稼働時間: " +
      (formatUptime(stats.uptimeSeconds) || "取得不可"));
    let html = "<p class='field-note'>" +
      lines.map(escapeHtml).join("<br>") + "</p>";
    if (stats.models.length > 0) {
      html += "<ul class='panel-list'>";
      for (const entry of stats.models) {
        const parts = [];
        if (entry.requests !== null) {
          parts.push(entry.requests.toLocaleString() + "件");
        }
        if (entry.totalTokens !== null) {
          parts.push(entry.totalTokens.toLocaleString() + " tok");
        } else {
          if (entry.promptTokens !== null) {
            parts.push("prompt " + entry.promptTokens.toLocaleString());
          }
          if (entry.completionTokens !== null) {
            parts.push("生成 " +
              entry.completionTokens.toLocaleString());
          }
        }
        const rate = modelStatsLabel(state.settings.modelStats &&
          state.settings.modelStats[entry.model]);
        if (rate) parts.push(rate);
        html += "<li><strong>" + escapeHtml(entry.model) + "</strong>" +
          (parts.length ? " — " + escapeHtml(parts.join(" · ")) : "") +
          "</li>";
      }
      html += "</ul>";
    }
    panel.innerHTML = html;
  } catch (error) {
    state.stats = null;
    panel.innerHTML = "<p class='field-note'>" +
      escapeHtml(panelUnavailableText(error)) + "</p>";
  }
}

function renderLanPanel(lan) {
  els.setLanEnabled.checked = Boolean(lan && lan.enabled);
  if (!lan) return;
  const lines = [];
  lines.push(lan.enabled
    ? "LAN公開は有効です。同じネットワークの端末からアクセスできます。"
    : "LAN公開は無効です（既定）。このPCからのみアクセスできます。");
  for (const url of lan.urls) lines.push("アクセスURL: " + url);
  if (lan.enabled && lan.urls.length === 0 && lan.port) {
    lines.push("ポート: " + lan.port +
      "（アクセスURLはサーバーのログを確認してください）");
  }
  lines.push(lan.apiKeyRequired
    ? "APIキーが必要です（接続する側で設定してください）。"
    : "APIキーは不要です。信頼できるネットワークでのみ有効にしてください。");
  els.lanStatus.innerHTML = lines.map(escapeHtml).join("<br>");
}

async function refreshLanPanel() {
  if (!els.lanStatus) return;
  try {
    const payload = await apiJsonWithTimeout("/v1/lan", 5000);
    state.lan = normalizeLanPayload(payload);
    if (!state.lan) throw new Error("応答形式が不明です");
    renderLanPanel(state.lan);
  } catch (error) {
    state.lan = null;
    els.lanStatus.textContent = panelUnavailableText(error);
  }
}

async function applyLanSetting() {
  const enabled = els.setLanEnabled.checked;
  if (enabled && !confirm(
      "LAN公開を有効にします。同じネットワークの他の端末から" +
      "このサーバーへアクセスできるようになります。よろしいですか？")) {
    els.setLanEnabled.checked = Boolean(state.lan && state.lan.enabled);
    return;
  }
  els.btnLanApply.disabled = true;
  try {
    const payload = await apiJson("/v1/lan", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ enabled }),
    });
    const lan = normalizeLanPayload(payload);
    if (lan && (lan.urls.length > 0 || lan.enabled === enabled)) {
      state.lan = lan;
      renderLanPanel(lan);
    } else {
      await refreshLanPanel();
    }
  } catch (error) {
    els.lanStatus.textContent = "LAN設定の変更に失敗: " + error.message;
    els.setLanEnabled.checked = Boolean(state.lan && state.lan.enabled);
  } finally {
    els.btnLanApply.disabled = false;
  }
}

function renderMcpPanel(mcp) {
  els.setMcpEnabled.checked = Boolean(mcp && mcp.enabled);
  els.setMcpAllowChat.checked = Boolean(mcp && mcp.allowChat);
  if (!mcp) return;
  let html = "<p class='field-note'>状態: " +
    (mcp.enabled ? (mcp.running ? "有効（稼働中）" : "有効")
      : "無効") +
    " · チャットからの利用: " + (mcp.allowChat ? "許可" : "不許可") +
    (mcp.error ? "<br>エラー: " + escapeHtml(mcp.error) : "") + "</p>";
  if (mcp.tools.length > 0) {
    html += "<ul class='panel-list'>";
    for (const tool of mcp.tools) {
      html += "<li><strong>" + escapeHtml(tool.name) + "</strong>" +
        (tool.description
          ? " — " + escapeHtml(tool.description) : "") + "</li>";
    }
    html += "</ul>";
  } else {
    html += "<p class='field-note'>利用可能なツールはありません。</p>";
  }
  els.mcpPanel.innerHTML = html;
}

async function refreshMcpPanel() {
  if (!els.mcpPanel) return;
  try {
    const payload = await apiJsonWithTimeout("/v1/mcp/status", 5000);
    state.mcp = normalizeMcpStatus(payload);
    if (!state.mcp) throw new Error("応答形式が不明です");
    renderMcpPanel(state.mcp);
  } catch (error) {
    state.mcp = null;
    els.mcpPanel.innerHTML = "<p class='field-note'>" +
      escapeHtml(panelUnavailableText(error)) + "</p>";
  }
}

async function applyMcpSetting() {
  els.btnMcpApply.disabled = true;
  try {
    const payload = await apiJson("/v1/mcp/config", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({
        enabled: els.setMcpEnabled.checked,
        allow_chat: els.setMcpAllowChat.checked,
      }),
    });
    const mcp = normalizeMcpStatus(payload);
    if (mcp && Array.isArray(payload.tools)) {
      state.mcp = mcp;
      renderMcpPanel(mcp);
    } else {
      await refreshMcpPanel();
    }
  } catch (error) {
    els.mcpPanel.innerHTML = "<p class='field-note'>" +
      escapeHtml("MCP設定の変更に失敗: " + error.message) + "</p>";
  } finally {
    els.btnMcpApply.disabled = false;
  }
}

async function refreshBackupPanel() {
  if (!els.backupList) return;
  try {
    const payload = await apiJsonWithTimeout("/v1/backup/list", 5000);
    state.backups = normalizeBackupList(payload);
    if (!state.backups) throw new Error("応答形式が不明です");
    if (payload && typeof payload.interval_hours === "number") {
      els.setBackupInterval.value = payload.interval_hours;
    }
    if (state.backups.length === 0) {
      els.backupList.innerHTML =
        "<p class='field-note'>バックアップはまだありません。</p>";
      return;
    }
    let html = "<ul class='panel-list'>";
    for (const backup of state.backups) {
      const parts = [];
      if (backup.createdAt) parts.push(backup.createdAt);
      if (backup.sizeBytes !== null) {
        parts.push(formatBytes(backup.sizeBytes));
      }
      html += "<li><strong>" + escapeHtml(backup.name) + "</strong>" +
        (parts.length ? " — " + escapeHtml(parts.join(" · ")) : "") +
        "</li>";
    }
    html += "</ul>";
    els.backupList.innerHTML = html;
  } catch (error) {
    state.backups = null;
    els.backupList.innerHTML = "<p class='field-note'>" +
      escapeHtml(panelUnavailableText(error)) + "</p>";
  }
}

async function createBackup() {
  els.btnBackupCreate.disabled = true;
  els.backupStatus.textContent = "バックアップを作成しています…";
  try {
    const payload = await apiJson("/v1/backup/create",
      { method: "POST" });
    const name = payload &&
      (payload.name || payload.file || payload.path);
    els.backupStatus.textContent = "バックアップを作成しました" +
      (name ? ": " + name : "。");
    await refreshBackupPanel();
  } catch (error) {
    els.backupStatus.textContent =
      "バックアップ作成に失敗: " + error.message;
  } finally {
    els.btnBackupCreate.disabled = false;
  }
}

async function saveBackupConfig() {
  const interval = Number(els.setBackupInterval.value);
  if (!Number.isFinite(interval) || interval < 0) {
    alert("自動バックアップ間隔は0以上の時間で入力してください" +
      "（0で無効）。");
    return;
  }
  els.btnBackupConfig.disabled = true;
  try {
    await apiJson("/v1/backup/config", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ interval_hours: interval }),
    });
    els.backupStatus.textContent = interval > 0
      ? "自動バックアップを" + interval + "時間間隔に設定しました。"
      : "自動バックアップを無効にしました。";
  } catch (error) {
    els.backupStatus.textContent =
      "自動バックアップ設定に失敗: " + error.message;
  } finally {
    els.btnBackupConfig.disabled = false;
  }
}

/* ================= 画面切替・サイドバー ================= */

function switchView(name) {
  for (const item of document.querySelectorAll(".side-nav-item")) {
    item.classList.toggle("is-active", item.dataset.view === name);
  }
  for (const view of document.querySelectorAll(".view")) {
    view.classList.toggle("is-active", view.id === "view-" + name);
  }
  closeSidebar();
  if (name !== "chat") refreshStatus();
}

function openSidebar() {
  els.sidebar.classList.add("is-open");
  els.scrim.hidden = false;
}
function closeSidebar() {
  els.sidebar.classList.remove("is-open");
  els.scrim.hidden = true;
}

function autoResizeComposer() {
  const input = els.composerInput;
  input.style.height = "auto";
  input.style.height = Math.min(input.scrollHeight, 180) + "px";
}

/* ================= 初期化 ================= */

function init() {
  const ids = {
    sidebar: "sidebar", scrim: "scrim",
    conversationList: "conversation-list",
    modelStatusBody: "model-status-body",
    modelSelect: "model-select",
    connectionBadge: "connection-badge",
    connectionBanner: "connection-banner",
    connectionBannerDetail: "connection-banner-detail",
    messageScroll: "message-scroll", messageList: "message-list",
    emptyState: "empty-state", emptyStateHint: "empty-state-hint",
    composerInput: "composer-input", btnSend: "btn-send", btnStop: "btn-stop",
    modelsList: "models-list", modelPathInput: "model-path-input",
    btnModelLoad: "btn-model-load", btnModelCancel: "btn-model-cancel",
    modelLoadStatus: "model-load-status",
    dashboardGrid: "dashboard-grid",
    settingsModal: "settings-modal", settingsHealth: "settings-health",
    setBaseUrl: "set-base-url", setApiKey: "set-api-key",
    setTemperature: "set-temperature", setTopP: "set-top-p",
    setTopK: "set-top-k", setMaxTokens: "set-max-tokens",
    setTemperatureRange: "set-temperature-range",
    setTopPRange: "set-top-p-range", setTopKRange: "set-top-k-range",
    setMaxTokensRange: "set-max-tokens-range",
    setCustomParams: "set-custom-params",
    btnReasoning: "btn-reasoning",
    reasoningMenu: "reasoning-menu",
    reasoningLabel: "reasoning-label",
    setCheckUpdates: "set-check-updates",
    updateBanner: "update-banner",
    updateBannerText: "update-banner-text",
    updateBannerLink: "update-banner-link",
    btnUpdateApply: "btn-update-apply",
    btnSavedDeleteAll: "btn-saved-delete-all",
    setSystemPrompt: "set-system-prompt",
    setResponseLanguage: "set-response-language",
    settingsLanguageNote: "settings-language-note",
    savedSection: "saved-section", savedList: "saved-list", savedNote: "saved-note",
    catalogList: "catalog-list", catalogSearch: "catalog-search",
    installedList: "installed-list",
    btnEmptyOpenModels: "btn-empty-open-models",
    attachmentChips: "attachment-chips",
    conversationSearch: "conversation-search",
    setRepetition: "set-repetition-penalty",
    setRepetitionRange: "set-repetition-penalty-range",
    setSystemPreset: "set-system-preset",
    setSystemPresetName: "set-system-preset-name",
    btnSaveSystemPreset: "btn-save-system-preset",
    btnDeleteSystemPreset: "btn-delete-system-preset",
    setParamPreset: "set-param-preset",
    setParamPresetName: "set-param-preset-name",
    btnSaveParamPreset: "btn-save-param-preset",
    btnDeleteParamPreset: "btn-delete-param-preset",
    statsPanel: "stats-panel", btnRefreshStats: "btn-refresh-stats",
    setLanEnabled: "set-lan-enabled", btnLanApply: "btn-lan-apply",
    lanStatus: "lan-status",
    mcpPanel: "mcp-panel", setMcpEnabled: "set-mcp-enabled",
    setMcpAllowChat: "set-mcp-allow-chat", btnMcpApply: "btn-mcp-apply",
    backupList: "backup-list", backupStatus: "backup-status",
    btnBackupCreate: "btn-backup-create",
    setBackupInterval: "set-backup-interval",
    btnBackupConfig: "btn-backup-config",
  };
  for (const [key, id] of Object.entries(ids)) els[key] = $(id);

  $("btn-new-chat").addEventListener("click", () => {
    switchView("chat");
    newConversation();
  });
  for (const item of document.querySelectorAll(".side-nav-item")) {
    item.addEventListener("click", () => switchView(item.dataset.view));
  }
  $("btn-open-sidebar").addEventListener("click", openSidebar);
  $("btn-close-sidebar").addEventListener("click", closeSidebar);
  els.scrim.addEventListener("click", closeSidebar);
  $("btn-refresh").addEventListener("click", refreshStatus);
  $("btn-banner-retry").addEventListener("click", refreshStatus);
  $("btn-banner-settings").addEventListener("click", openSettings);
  $("btn-banner-dismiss").addEventListener("click", () => {
    state.bannerDismissed = true;
    els.connectionBanner.hidden = true;
  });
  els.btnUpdateApply.addEventListener("click", applyUpdate);
  $("btn-update-dismiss").addEventListener("click", () => {
    els.updateBanner.hidden = true;
    clearUpdateRecord(UPDATE_PENDING_KEY);
    clearUpdateRecord(UPDATE_FAILURE_KEY);
    try {
      if (state.updateVersion) {
        localStorage.setItem(UPDATE_DISMISSED_KEY, state.updateVersion);
      }
    } catch (_e) { /* 保存できなくても閉じる動作は行う */ }
  });
  $("btn-open-settings").addEventListener("click", openSettings);
  $("btn-close-settings").addEventListener("click", closeSettings);
  $("btn-settings-cancel").addEventListener("click", closeSettings);
  $("btn-settings-save").addEventListener("click", saveSettingsFromForm);
  for (const [rangeEl, numberEl] of paramFieldPairs()) {
    rangeEl.addEventListener("input", () => {
      numberEl.value = rangeEl.value;
    });
    numberEl.addEventListener("input",
      () => syncParamRange(rangeEl, numberEl));
  }
  els.setCustomParams.addEventListener("change", applyCustomParamsMode);
  els.btnSavedDeleteAll.addEventListener("click",
    deleteAllSavedSessions);
  els.settingsModal.addEventListener("click", (event) => {
    if (event.target === els.settingsModal) closeSettings();
  });
  els.modelSelect.addEventListener("change", () => {
    const value = els.modelSelect.value;
    if (!value) {
      state.selectedModel = "";
      return;
    }
    if (value.startsWith("path:")) {
      const path = value.slice("path:".length);
      const id = modelIdFromPath(path);
      const loaded = state.models.some(
        (model) => model.id === id && model.status === "loaded");
      if (loaded) {
        state.selectedModel = id;
        noteSelectedModel(id);
        renderModelStatusCard();
        return;
      }
      // 未ロードのインストール済みモデルはその場で読み込み開始。
      loadModelByPath(path);
      return;
    }
    state.selectedModel = value.startsWith("model:")
      ? value.slice("model:".length) : value;
    noteSelectedModel(state.selectedModel);
    renderModelStatusCard();
  });
  els.btnReasoning.addEventListener("click", (event) => {
    event.stopPropagation();
    const opening = els.reasoningMenu.hidden;
    els.reasoningMenu.hidden = !opening;
    els.btnReasoning.setAttribute("aria-expanded",
      opening ? "true" : "false");
  });
  for (const item of els.reasoningMenu.querySelectorAll("[data-effort]")) {
    item.addEventListener("click", () => {
      setReasoningEffort(item.dataset.effort);
      closeReasoningMenu();
      els.composerInput.focus();
    });
  }
  document.addEventListener("click", (event) => {
    if (!els.reasoningMenu.hidden &&
        !event.target.closest(".reasoning-control")) {
      closeReasoningMenu();
    }
  });
  document.addEventListener("keydown", (event) => {
    if (event.key === "Escape") closeReasoningMenu();
  });
  syncReasoningControl();
  els.btnSend.addEventListener("click", sendMessage);
  els.btnStop.addEventListener("click", () => {
    if (state.abortController) state.abortController.abort();
  });
  els.composerInput.addEventListener("input", autoResizeComposer);
  els.composerInput.addEventListener("keydown", (event) => {
    if (event.key === "Enter" && !event.shiftKey && !event.isComposing) {
      event.preventDefault();
      sendMessage();
    }
  });
  els.btnModelLoad.addEventListener("click", loadModel);
  if (els.btnEmptyOpenModels) {
    els.btnEmptyOpenModels.addEventListener("click",
      () => switchView("models"));
  }
  els.catalogSearch.addEventListener("input", renderCatalog);
  $("btn-attach").addEventListener("click", () => $("file-input").click());
  $("file-input").addEventListener("change", (event) => {
    addAttachments(event.target.files);
    event.target.value = "";
  });
  $("btn-export-md").addEventListener("click", () => exportConversation("md"));
  $("btn-export-txt").addEventListener("click",
    () => exportConversation("txt"));
  $("btn-export-json").addEventListener("click",
    () => exportConversation("json"));
  $("btn-export-all-md").addEventListener("click",
    () => exportAllConversations("md"));
  $("btn-export-all-json").addEventListener("click",
    () => exportAllConversations("json"));
  $("btn-import-conversations").addEventListener("click",
    () => $("import-file-input").click());
  $("import-file-input").addEventListener("change", (event) => {
    importConversationsFromFile(event.target.files[0]);
    event.target.value = "";
  });
  els.conversationSearch.addEventListener("input", () => {
    state.conversationQuery = els.conversationSearch.value;
    renderConversationList();
  });
  els.setSystemPreset.addEventListener("change", onSystemPresetChange);
  els.setParamPreset.addEventListener("change", onParamPresetChange);
  els.btnSaveSystemPreset.addEventListener("click",
    saveCustomSystemPreset);
  els.btnDeleteSystemPreset.addEventListener("click",
    deleteCustomSystemPreset);
  els.btnSaveParamPreset.addEventListener("click", saveCustomParamPreset);
  els.btnDeleteParamPreset.addEventListener("click",
    deleteCustomParamPreset);
  els.setSystemPrompt.addEventListener("input", () => {
    const prompt = resolveSystemPresetPrompt(els.setSystemPreset.value,
      state.settings.customSystemPresets);
    if (prompt !== null && prompt !== els.setSystemPrompt.value) {
      els.setSystemPreset.value = "__unsaved__";
      syncPresetDeleteButtons();
    }
  });
  for (const [rangeEl, numberEl] of paramFieldPairs()) {
    const markUnsaved = () => {
      if (els.setParamPreset.value) {
        els.setParamPreset.value = "";
        syncPresetDeleteButtons();
      }
    };
    rangeEl.addEventListener("input", markUnsaved);
    numberEl.addEventListener("input", markUnsaved);
  }
  els.btnRefreshStats.addEventListener("click", refreshStatsPanel);
  els.btnLanApply.addEventListener("click", applyLanSetting);
  els.btnMcpApply.addEventListener("click", applyMcpSetting);
  els.btnBackupCreate.addEventListener("click", createBackup);
  els.btnBackupConfig.addEventListener("click", saveBackupConfig);
  els.btnModelCancel.addEventListener("click", cancelModelLoad);

  if (state.conversations.length > 0) {
    state.currentId = sortConversations(state.conversations)[0].id;
  }
  renderConversationList();
  renderMessages();
  // トレイの右クリックメニュー「設定」からは #settings 付きで開く。
  if (location.hash === "#settings") {
    openSettings();
  }
  refreshStatus();
  // サーバー起動直後などに未接続表示が残らないよう定期的に再確認する
  setInterval(() => { if (!state.generating) refreshStatus(); }, 10000);
}

if (typeof document !== "undefined") {
  document.addEventListener("DOMContentLoaded", init);
}

/* Nodeでの単体テスト用（ブラウザでは無効） */
if (typeof module !== "undefined" && module.exports) {
  module.exports = { escapeHtml, renderMarkdown, createSseParser, formatBytes,
    attachmentBlock, sanitizeFilename, buildExportMarkdown, buildExportText,
    savedImportConversation, catalogSupportLabel, downloadPercent,
    isDownloadActive, downloadSpeedLabel, downloadEtaLabel,
    buildSystemPrompt, isJapaneseLanguage, effectiveBaseUrl,
    parseVersion, compareVersions, isNewerVersion, quoteForReply,
    splitThinkContent, isReasoningModelName, renderAssistantContent,
    normalizedReasoningEffort, modelSelectEntries,
    modelIdFromPath, messageCopyText, updateProgressText,
    pendingUpdateOutcome, applyMessageEdit,
    normalizeConversation, sortConversations, filterConversations,
    conversationMatchesQuery, validateConversationTitle,
    SYSTEM_PROMPT_PRESETS, PARAM_PRESETS, normalizeGenerationParams,
    findPreset, resolveSystemPresetPrompt, resolveParamPreset,
    snapshotModelSettings, applyModelSettings,
    updateModelStats, modelStatsLabel,
    buildExportJson, buildAllExportMarkdown, parseMarkdownConversation,
    parseImportedConversations,
    isTextAttachment, attachmentLanguage, looksBinaryText,
    validateAttachment, formatUptime, normalizeStatsPayload,
    normalizeLanPayload, normalizeMcpStatus, normalizeBackupList };
}
