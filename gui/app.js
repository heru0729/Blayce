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
    "\n\n--- 添付ファイル: " + file.name + " ---\n```\n" +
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
    return Array.isArray(parsed) ? parsed : [];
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
      file.architecture ? "arch: " + file.architecture : ""]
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
  const sorted = [...state.conversations]
    .sort((a, b) => b.updatedAt - a.updatedAt);
  if (sorted.length === 0) {
    list.innerHTML = "<li class='conversation-empty'>まだ会話がありません</li>";
    return;
  }
  for (const conversation of sorted) {
    const item = document.createElement("li");
    item.className = "conversation-item" +
      (conversation.id === state.currentId ? " is-active" : "");
    const title = document.createElement("span");
    title.className = "conversation-title";
    title.textContent = conversation.title || "無題の会話";
    title.title = title.textContent;
    const del = document.createElement("button");
    del.className = "conversation-delete";
    del.textContent = "✕";
    del.setAttribute("aria-label", "会話を削除");
    del.addEventListener("click", (event) => {
      event.stopPropagation();
      deleteConversation(conversation.id);
    });
    item.append(title, del);
    item.addEventListener("click", () => {
      state.currentId = conversation.id;
      renderConversationList();
      renderMessages();
      closeSidebar();
    });
    list.appendChild(item);
  }
}

function newConversation() {
  const conversation = {
    id: newId(),
    title: "",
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
  if (index === 0) conversation.title = next[0].content.slice(0, 40);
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
    if (file.size > MAX_ATTACHMENT_BYTES ||
        total + file.size > MAX_ATTACHMENT_TOTAL_BYTES) {
      alert(file.name + " は大きすぎます（1ファイル " +
        formatBytes(MAX_ATTACHMENT_BYTES) + "、合計 " +
        formatBytes(MAX_ATTACHMENT_TOTAL_BYTES) + " まで）。");
      continue;
    }
    const content = await file.text();
    if (content.includes("\u0000")) {
      alert(file.name + " はテキストファイルではないようです。");
      continue;
    }
    state.attachments.push({ name: file.name, size: file.size, content });
  }
  renderAttachmentChips();
}

/* ================= 会話の書き出し ================= */

function exportConversation(format) {
  const conversation = currentConversation();
  if (!conversation || conversation.messages.length === 0) {
    alert("書き出す会話がありません。");
    return;
  }
  const isMarkdown = format === "md";
  const content = isMarkdown
    ? buildExportMarkdown(conversation)
    : buildExportText(conversation);
  const blob = new Blob([content],
    { type: isMarkdown ? "text/markdown;charset=utf-8"
                       : "text/plain;charset=utf-8" });
  const anchor = document.createElement("a");
  anchor.href = URL.createObjectURL(blob);
  anchor.download = sanitizeFilename(conversation.title) +
    (isMarkdown ? ".md" : ".txt");
  anchor.click();
  setTimeout(() => URL.revokeObjectURL(anchor.href), 1000);
}

/* ================= 設定 ================= */

function paramFieldPairs() {
  return [
    [els.setTemperatureRange, els.setTemperature],
    [els.setTopPRange, els.setTopP],
    [els.setTopKRange, els.setTopK],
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
  syncReasoningControl();
}

function closeReasoningMenu() {
  if (!els.reasoningMenu || els.reasoningMenu.hidden) return;
  els.reasoningMenu.hidden = true;
  els.btnReasoning.setAttribute("aria-expanded", "false");
}

function openSettings() {
  const s = state.settings;
  els.setBaseUrl.value = s.baseUrl;
  els.setApiKey.value = s.apiKey;
  els.setTemperature.value = s.temperature;
  els.setTopP.value = s.topP;
  els.setTopK.value = s.topK;
  els.setMaxTokens.value = s.maxTokens;
  els.setCustomParams.checked = Boolean(s.customParams);
  els.setCheckUpdates.checked = s.checkUpdates !== false;
  for (const [rangeEl, numberEl] of paramFieldPairs()) {
    syncParamRange(rangeEl, numberEl);
  }
  applyCustomParamsMode();
  els.setSystemPrompt.value = s.systemPrompt;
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
  els.settingsModal.hidden = false;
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
    baseUrl: els.setBaseUrl.value.trim(),
    apiKey: els.setApiKey.value,
    temperature: Math.min(2, Math.max(0,
      number(els.setTemperature.value, defaultSettings.temperature))),
    topP: Math.min(1, Math.max(0,
      number(els.setTopP.value, defaultSettings.topP))),
    topK: Math.max(0,
      Math.trunc(number(els.setTopK.value, defaultSettings.topK))),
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
        return;
      }
      // 未ロードのインストール済みモデルはその場で読み込み開始。
      loadModelByPath(path);
      return;
    }
    state.selectedModel = value.startsWith("model:")
      ? value.slice("model:".length) : value;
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
  els.btnModelCancel.addEventListener("click", cancelModelLoad);

  if (state.conversations.length > 0) {
    const sorted = [...state.conversations]
      .sort((a, b) => b.updatedAt - a.updatedAt);
    state.currentId = sorted[0].id;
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
    pendingUpdateOutcome, applyMessageEdit };
}
