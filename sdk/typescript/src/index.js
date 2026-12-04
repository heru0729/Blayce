const DEFAULT_BASE_URL = "http://127.0.0.1:8080";
const DEFAULT_TIMEOUT_MS = 120_000;

function parsePayload(text) {
  if (!text) return null;
  try {
    return JSON.parse(text);
  } catch {
    return text;
  }
}

function errorDetails(payload, fallback) {
  if (payload && typeof payload === "object") {
    const detail = payload.error && typeof payload.error === "object"
      ? payload.error
      : payload;
    return {
      message: String(detail.message ?? fallback),
      type: String(detail.type ?? ""),
    };
  }
  return { message: fallback, type: "" };
}

function delay(ms) {
  return new Promise((resolve) => setTimeout(resolve, ms));
}

function normalizeToolCall(value) {
  const functionValue =
    value.function && typeof value.function === "object" ? value.function : {};
  const name = String(functionValue.name ?? value.name ?? "");
  const rawArguments = functionValue.arguments ?? value.arguments ?? {};
  let parsed = {};
  if (typeof rawArguments === "string") {
    try {
      parsed = JSON.parse(rawArguments || "{}");
    } catch {
      parsed = {};
    }
  } else if (rawArguments && typeof rawArguments === "object" &&
             !Array.isArray(rawArguments)) {
    parsed = rawArguments;
  }
  if (!parsed || typeof parsed !== "object" || Array.isArray(parsed)) {
    parsed = {};
  }
  return {
    id: String(value.id ?? ""),
    name,
    arguments: parsed,
    rawArguments:
      typeof rawArguments === "string" ? rawArguments : JSON.stringify(parsed),
  };
}

export class NexusAPIError extends Error {
  constructor(status, message, errorType = "", body = null) {
    super(message);
    this.name = "NexusAPIError";
    this.status = status;
    this.errorType = errorType;
    this.body = body;
  }
}

export class NexusTimeoutError extends NexusAPIError {
  constructor(message = "request timed out") {
    super(0, message, "timeout_error");
    this.name = "NexusTimeoutError";
  }
}

export class NexusAbortError extends NexusAPIError {
  constructor(message = "request aborted") {
    super(0, message, "cancelled");
    this.name = "NexusAbortError";
  }
}

export class ToolError extends Error {
  constructor(message) {
    super(message);
    this.name = "ToolError";
  }
}

export class ToolApprovalError extends ToolError {
  constructor(call) {
    super(`tool call was not approved: ${call.name}`);
    this.name = "ToolApprovalError";
    this.call = call;
  }
}

export class ToolExecutionError extends ToolError {
  constructor(call, message) {
    super(`tool execution failed for ${call.name}: ${message}`);
    this.name = "ToolExecutionError";
    this.call = call;
  }
}

export class ToolTimeoutError extends ToolError {
  constructor(call, timeoutMs) {
    super(`tool execution timed out after ${timeoutMs}ms: ${call.name}`);
    this.name = "ToolTimeoutError";
    this.call = call;
    this.timeoutMs = timeoutMs;
  }
}

export class ToolCancelledError extends ToolError {
  constructor(message = "tool execution was cancelled") {
    super(message);
    this.name = "ToolCancelledError";
  }
}

export class ToolLoopLimitError extends ToolError {
  constructor(rounds, last = null) {
    super(`tool loop exceeded ${rounds} rounds`);
    this.name = "ToolLoopLimitError";
    this.rounds = rounds;
    this.last = last;
  }
}

export function assistantToolMessage(result) {
  return {
    role: "assistant",
    content: result.content ? result.content : null,
    tool_calls: result.message?.tool_calls ?? [],
  };
}

export function toolResultMessage(call, content) {
  const callId = typeof call === "string" ? call : call.id;
  if (!callId) throw new Error("tool_call_id must not be empty");
  const payload = typeof content === "string"
    ? content
    : JSON.stringify(content);
  const message = {
    role: "tool",
    tool_call_id: callId,
    content: payload,
  };
  const name = typeof call === "string" ? null : call.name;
  if (name) message.name = name;
  return message;
}

function executeToolWithTimeout(executor, call, timeoutMs, signal) {
  return new Promise((resolve, reject) => {
    if (!Number.isFinite(timeoutMs) || timeoutMs <= 0) {
      reject(new Error("toolTimeoutMs must be positive"));
      return;
    }
    if (signal?.aborted) {
      reject(new ToolCancelledError());
      return;
    }
    let settled = false;
    const cleanup = () => {
      clearTimeout(timer);
      if (signal) signal.removeEventListener("abort", onAbort);
    };
    const finish = (callback, value) => {
      if (settled) return;
      settled = true;
      cleanup();
      callback(value);
    };
    const onAbort = () => finish(reject, new ToolCancelledError());
    const timer = setTimeout(() => {
      finish(reject, new ToolTimeoutError(call, timeoutMs));
    }, timeoutMs);
    if (signal) signal.addEventListener("abort", onAbort, { once: true });
    Promise.resolve()
      .then(() => executor(call))
      .then(
        (value) => finish(resolve, value),
        (error) => finish(
          reject,
          new ToolExecutionError(call, error?.message ?? String(error)),
        ),
      );
  });
}

export class NexusClient {
  constructor(options = {}) {
    if (typeof options === "string") options = { baseUrl: options };
    this.baseUrl = (options.baseUrl ?? DEFAULT_BASE_URL).replace(/\/+$/, "");
    this.apiKey = options.apiKey ?? null;
    this.timeoutMs = options.timeoutMs ?? DEFAULT_TIMEOUT_MS;
    this.fetchImpl = options.fetch ?? globalThis.fetch;
    if (typeof this.fetchImpl !== "function") {
      throw new Error("NexusClient requires a fetch implementation");
    }
  }

  async #fetchRaw(method, path, body, options = {}) {
    const timeoutMs = options.timeoutMs ?? this.timeoutMs;
    const controller = new AbortController();
    let timedOut = false;
    const timer = timeoutMs > 0
      ? setTimeout(() => {
          timedOut = true;
          controller.abort();
        }, timeoutMs)
      : null;
    const external = options.signal;
    const onAbort = () => controller.abort(external.reason);
    if (external) {
      if (external.aborted) {
        if (timer) clearTimeout(timer);
        throw new NexusAbortError();
      }
      external.addEventListener("abort", onAbort, { once: true });
    }
    const headers = { Accept: "application/json" };
    if (this.apiKey) headers.Authorization = `Bearer ${this.apiKey}`;
    let data;
    if (body !== undefined && body !== null) {
      headers["Content-Type"] = "application/json";
      data = JSON.stringify(body);
    }
    try {
      const response = await this.fetchImpl(this.baseUrl + path, {
        method,
        headers,
        body: data,
        signal: controller.signal,
      });
      if (!response.ok) {
        const text = await response.text();
        const payload = parsePayload(text);
        const details = errorDetails(payload, `HTTP ${response.status}`);
        throw new NexusAPIError(response.status, details.message,
                                details.type, payload);
      }
      return response;
    } catch (error) {
      if (error instanceof NexusAPIError) throw error;
      if (timedOut) throw new NexusTimeoutError();
      if (external?.aborted) throw new NexusAbortError();
      throw new NexusAPIError(0, error?.message ?? "network error",
                              "network_error");
    } finally {
      if (timer) clearTimeout(timer);
      if (external) external.removeEventListener("abort", onAbort);
    }
  }

  async request(method, path, body = null, options = {}) {
    const retry = options.retry ?? {};
    const enabled = options.retry === true || (retry && retry.maxAttempts > 0);
    const maxAttempts = options.retry === true
      ? 2
      : Math.max(0, Number(retry.maxAttempts ?? 0));
    const methods = new Set(retry.methods ?? ["GET", "HEAD"]);
    for (let attempt = 0; ; attempt += 1) {
      try {
        const response = await this.#fetchRaw(method, path, body, options);
        const text = await response.text();
        return parsePayload(text);
      } catch (error) {
        const status = error instanceof NexusAPIError ? error.status : -1;
        const retryable = enabled && methods.has(method.toUpperCase()) &&
          attempt < maxAttempts &&
          (status === 0 || status === 429 || status >= 500);
        if (!retryable) throw error;
        const base = Number(retry.baseDelayMs ?? 250);
        const max = Number(retry.maxDelayMs ?? 2_000);
        await delay(Math.min(base * (2 ** attempt), max));
      }
    }
  }

  health(options = {}) {
    return this.request("GET", "/health", null, options);
  }

  models(options = {}) {
    return this.request("GET", "/v1/models", null, options);
  }

  model(modelId, options = {}) {
    return this.request("GET",
                        `/v1/models/${encodeURIComponent(modelId)}`,
                        null, options);
  }

  modelStatus(modelId, options = {}) {
    return this.request(
      "GET", `/v1/models/${encodeURIComponent(modelId)}/status`, null, options);
  }

  loadModel(path, options = {}) {
    return this.request("POST", "/v1/models/load", { path }, options);
  }

  unloadModel(options = {}) {
    return this.request("POST", "/v1/models/unload", {}, options);
  }

  cancelModelLoad(options = {}) {
    return this.request("POST", "/v1/models/load/cancel", {}, options);
  }

  async chat(messages, options = {}) {
    const {
      model, tools, toolChoice, parallelToolCalls, maxToolCalls,
      signal, timeoutMs, retry, ...params
    } = options;
    if (params.stream === true) {
      throw new Error("use chatStream() for streaming");
    }
    const body = { messages, ...params };
    if (model !== undefined) body.model = model;
    if (tools !== undefined) body.tools = tools;
    if (toolChoice !== undefined) body.tool_choice = toolChoice;
    if (parallelToolCalls !== undefined) {
      body.parallel_tool_calls = parallelToolCalls;
    }
    if (maxToolCalls !== undefined) body.max_tool_calls = maxToolCalls;
    const raw = await this.request(
      "POST", "/v1/chat/completions", body, { signal, timeoutMs, retry });
    const choice = raw.choices?.[0] ?? {};
    const message = choice.message ?? {};
    const usage = raw.usage ?? {};
    const toolCalls = (message.tool_calls ?? [])
      .filter((value) => value && typeof value === "object")
      .map(normalizeToolCall);
    return {
      content: String(message.content ?? ""),
      finishReason: String(choice.finish_reason ?? ""),
      model: String(raw.model ?? ""),
      promptTokens: Number(usage.prompt_tokens ?? 0),
      completionTokens: Number(usage.completion_tokens ?? 0),
      raw,
      message,
      toolCalls,
    };
  }

  async *chatStream(messages, options = {}) {
    const { model, signal, timeoutMs, ...params } = options;
    const body = { messages, ...params, stream: true };
    if (model !== undefined) body.model = model;
    const response = await this.#fetchRaw(
      "POST", "/v1/chat/completions", body, { signal, timeoutMs });
    const reader = response.body?.getReader();
    if (!reader) throw new NexusAPIError(0, "streaming body is unavailable",
                                        "stream_error");
    const decoder = new TextDecoder();
    let buffer = "";
    try {
      for (;;) {
        if (signal?.aborted) {
          await reader.cancel();
          throw new NexusAbortError();
        }
        const { done, value } = await reader.read();
        if (done) break;
        buffer += decoder.decode(value, { stream: true });
        let boundary;
        while ((boundary = buffer.indexOf("\n\n")) >= 0) {
          const block = buffer.slice(0, boundary);
          buffer = buffer.slice(boundary + 2);
          const data = block.split(/\r?\n/)
            .filter((line) => line.startsWith("data:"))
            .map((line) => line.slice(5).trim())
            .join("\n");
          if (!data) continue;
          if (data === "[DONE]") return;
          let event;
          try {
            event = JSON.parse(data);
          } catch {
            continue;
          }
          const choice = event.choices?.[0] ?? {};
          const delta = choice.delta ?? {};
          if (delta.content) yield String(delta.content);
        }
      }
    } finally {
      reader.releaseLock?.();
    }
  }

  embeddings(input, options = {}) {
    const { model, signal, timeoutMs, retry, ...params } = options;
    const body = { input, ...params };
    if (model !== undefined) body.model = model;
    return this.request("POST", "/v1/embeddings", body,
                        { signal, timeoutMs, retry });
  }

  createSession(options = {}) {
    const { model, systemPrompt, signal, timeoutMs, retry, ...params } = options;
    const body = { ...params };
    if (model !== undefined) body.model = model;
    if (systemPrompt !== undefined) body.system_prompt = systemPrompt;
    return this.request("POST", "/v1/sessions", body,
                        { signal, timeoutMs, retry });
  }

  sessions(options = {}) {
    return this.request("GET", "/v1/sessions", null, options);
  }

  session(sessionId, options = {}) {
    return this.request(
      "GET", `/v1/sessions/${encodeURIComponent(sessionId)}`, null, options);
  }

  addMessage(sessionId, role, content, options = {}) {
    return this.request(
      "POST", `/v1/sessions/${encodeURIComponent(sessionId)}/messages`,
      { role, content }, options);
  }

  sessionChat(sessionId, prompt, options = {}) {
    const { maxTokens = 128, signal, timeoutMs, retry, ...params } = options;
    return this.request(
      "POST", `/v1/sessions/${encodeURIComponent(sessionId)}/completions`,
      { prompt, max_tokens: maxTokens, ...params },
      { signal, timeoutMs, retry });
  }

  deleteSession(sessionId, options = {}) {
    return this.request(
      "DELETE", `/v1/sessions/${encodeURIComponent(sessionId)}`,
      null, options);
  }

  async runToolLoop(messages, tools, executor, options = {}) {
    const {
      approve, maxRounds = 4, toolTimeoutMs = 30_000, model, signal,
      ...chatOptions
    } = options;
    if (typeof executor !== "function") {
      throw new TypeError("executor must be a function");
    }
    if (!Number.isInteger(maxRounds) || maxRounds < 1 || maxRounds > 20) {
      throw new RangeError("maxRounds must be between 1 and 20");
    }
    const conversation = messages.map((message) => ({ ...message }));
    const executions = [];
    let last = null;
    for (let round = 0; round < maxRounds; round += 1) {
      if (signal?.aborted) throw new ToolCancelledError();
      last = await this.chat(conversation, {
        ...chatOptions, model, tools, signal,
      });
      if (!last.toolCalls.length) {
        return { chat: last, messages: conversation, executions };
      }
      if (typeof approve !== "function") {
        throw new ToolApprovalError(last.toolCalls[0]);
      }
      for (const call of last.toolCalls) {
        const approved = await approve(call);
        if (!approved) throw new ToolApprovalError(call);
      }
      conversation.push(assistantToolMessage(last));
      for (const call of last.toolCalls) {
        const started = performance.now();
        let value;
        try {
          value = await executeToolWithTimeout(
            executor, call, toolTimeoutMs, signal);
        } catch (error) {
          executions.push({
            call,
            result: null,
            durationMs: performance.now() - started,
            error: error?.message ?? String(error),
          });
          throw error;
        }
        const durationMs = performance.now() - started;
        executions.push({ call, result: value, durationMs, error: "" });
        conversation.push(toolResultMessage(call, value));
      }
    }
    throw new ToolLoopLimitError(maxRounds, last);
  }
}

export {
  normalizeToolCall,
  executeToolWithTimeout,
};
