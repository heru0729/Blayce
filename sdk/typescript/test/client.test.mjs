import test from "node:test";
import assert from "node:assert/strict";
import http from "node:http";

import {
  NexusAPIError,
  NexusClient,
  ToolApprovalError,
  ToolLoopLimitError,
  ToolTimeoutError,
  assistantToolMessage,
  toolResultMessage,
} from "../src/index.js";

function json(response, status, payload) {
  const body = JSON.stringify(payload);
  response.writeHead(status, {
    "Content-Type": "application/json",
    "Content-Length": Buffer.byteLength(body),
  });
  response.end(body);
}

async function readBody(request) {
  const chunks = [];
  for await (const chunk of request) chunks.push(chunk);
  const text = Buffer.concat(chunks).toString("utf8");
  return text ? JSON.parse(text) : {};
}

let retryCount = 0;
const server = http.createServer(async (request, response) => {
  const url = new URL(request.url ?? "/", "http://localhost");
  if (request.method === "GET" && url.pathname === "/health") {
    json(response, 200, { status: "ok", model_loaded: true });
    return;
  }
  if (request.method === "GET" && url.pathname === "/v1/models") {
    json(response, 200, {
      object: "list",
      data: [{ id: "test.gguf", object: "model" }],
    });
    return;
  }
  if (request.method === "GET" &&
      url.pathname === "/v1/models/test.gguf/status") {
    json(response, 200, { id: "test.gguf", loaded: true });
    return;
  }
  if (request.method === "GET" && url.pathname === "/retry-once") {
    retryCount += 1;
    if (retryCount === 1) {
      json(response, 503, { error: { message: "busy", type: "busy" } });
    } else {
      json(response, 200, { ok: true, attempts: retryCount });
    }
    return;
  }
  if (request.method === "POST" &&
      url.pathname === "/v1/chat/completions") {
    const body = await readBody(request);
    if (body.stream) {
      response.writeHead(200, {
        "Content-Type": "text/event-stream",
        Connection: "close",
      });
      response.write(`data: ${JSON.stringify({
        choices: [{ delta: { content: "hel" } }],
      })}\n\n`);
      response.write(`data: ${JSON.stringify({
        choices: [{ delta: { content: "lo" } }],
      })}\n\n`);
      response.end("data: [DONE]\n\n");
      return;
    }
    const hasToolResult = (body.messages ?? []).some(
      (message) => message.role === "tool");
    if (body.tools?.length && !hasToolResult) {
      json(response, 200, {
        model: "test.gguf",
        choices: [{
          message: {
            role: "assistant",
            content: null,
            tool_calls: [{
              id: "call-1",
              type: "function",
              function: {
                name: "clock",
                arguments: "{\"zone\":\"UTC\"}",
              },
            }],
          },
          finish_reason: "tool_calls",
        }],
        usage: { prompt_tokens: 3, completion_tokens: 4 },
      });
      return;
    }
    json(response, 200, {
      model: "test.gguf",
      choices: [{
        message: { role: "assistant", content: "hello" },
        finish_reason: "stop",
      }],
      usage: { prompt_tokens: 2, completion_tokens: 1 },
    });
    return;
  }
  if (request.method === "POST" && url.pathname === "/v1/embeddings") {
    json(response, 200, { object: "list", data: [{ embedding: [0.1, 0.2] }] });
    return;
  }
  if (request.method === "POST" && url.pathname === "/v1/models/load") {
    json(response, 202, { state: "loading", progress: "queued" });
    return;
  }
  if (request.method === "POST" && url.pathname === "/v1/models/unload") {
    json(response, 200, { loaded: false, state: "unloaded" });
    return;
  }
  if (request.method === "POST" &&
      url.pathname === "/v1/models/load/cancel") {
    json(response, 202, { state: "cancelling" });
    return;
  }
  if (request.method === "POST" && url.pathname === "/v1/sessions") {
    json(response, 200, { id: "sess-1" });
    return;
  }
  if (request.method === "POST" &&
      url.pathname === "/v1/sessions/sess-1/messages") {
    json(response, 200, { id: "sess-1", message_count: 1 });
    return;
  }
  if (request.method === "POST" &&
      url.pathname === "/v1/sessions/sess-1/completions") {
    json(response, 200, { session_id: "sess-1" });
    return;
  }
  if (request.method === "DELETE" &&
      url.pathname === "/v1/sessions/sess-1") {
    json(response, 200, { id: "sess-1", deleted: true });
    return;
  }
  if (request.method === "POST" && url.pathname === "/error") {
    json(response, 422, {
      error: { message: "bad schema", type: "structured_output_error" },
    });
    return;
  }
  json(response, 404, { error: { message: "not found" } });
});

await new Promise((resolve) => server.listen(0, "127.0.0.1", resolve));
const { port } = server.address();
const baseUrl = `http://127.0.0.1:${port}`;
const client = new NexusClient({ baseUrl, apiKey: "secret", timeoutMs: 5_000 });

test.after(() => new Promise((resolve) => server.close(resolve)));

test("health, models, status, and retry", async () => {
  assert.equal((await client.health()).status, "ok");
  assert.equal((await client.models()).object, "list");
  assert.equal((await client.modelStatus("test.gguf")).loaded, true);
  assert.equal((await client.loadModel("test.gguf")).state, "loading");
  assert.equal((await client.cancelModelLoad()).state, "cancelling");
  assert.equal((await client.unloadModel()).loaded, false);
  const retried = await client.request("GET", "/retry-once", null, {
    retry: { maxAttempts: 2, baseDelayMs: 1 },
  });
  assert.equal(retried.ok, true);
  assert.equal(retried.attempts, 2);
});

test("chat and streaming", async () => {
  const result = await client.chat(
    [{ role: "user", content: "hi" }], { max_tokens: 4 });
  assert.equal(result.content, "hello");
  assert.equal(result.promptTokens, 2);
  let streamed = "";
  for await (const delta of client.chatStream(
    [{ role: "user", content: "hi" }])) {
    streamed += delta;
  }
  assert.equal(streamed, "hello");
});

test("embeddings and sessions", async () => {
  assert.deepEqual(
    (await client.embeddings("hello")).data[0].embedding, [0.1, 0.2]);
  assert.equal((await client.createSession({ systemPrompt: "x" })).id,
               "sess-1");
  assert.equal((await client.addMessage("sess-1", "user", "hi")).message_count,
               1);
  assert.equal((await client.sessionChat("sess-1", "hi")).session_id,
               "sess-1");
  assert.equal((await client.deleteSession("sess-1")).deleted, true);
});

test("tool calls require approval and preserve real results", async () => {
  const tools = [{
    type: "function",
    function: {
      name: "clock",
      parameters: { type: "object", properties: { zone: { type: "string" } } },
    },
  }];
  const result = await client.chat(
    [{ role: "user", content: "time?" }], { tools });
  assert.equal(result.finishReason, "tool_calls");
  assert.equal(result.toolCalls.length, 1);
  assert.equal(result.toolCalls[0].name, "clock");
  assert.equal(result.toolCalls[0].arguments.zone, "UTC");
  const assistant = assistantToolMessage(result);
  assert.equal(assistant.content, null);
  assert.equal(assistant.tool_calls[0].id, "call-1");
  const toolMessage = toolResultMessage(result.toolCalls[0],
                                        { clock: "12:00" });
  assert.equal(toolMessage.role, "tool");
  assert.equal(toolMessage.tool_call_id, "call-1");
  assert.deepEqual(JSON.parse(toolMessage.content), { clock: "12:00" });

  const loop = await client.runToolLoop(
    [{ role: "user", content: "time?" }],
    tools,
    async () => ({ clock: "12:00" }),
    { approve: () => true },
  );
  assert.equal(loop.chat.content, "hello");
  assert.equal(loop.executions[0].call.name, "clock");
  assert.ok(loop.messages.some((message) => message.role === "tool"));
});

test("tool approval, timeout, and loop limits", async () => {
  const tools = [{ type: "function", function: { name: "clock" } }];
  await assert.rejects(
    client.runToolLoop(
      [{ role: "user", content: "time?" }], tools,
      () => "never", { approve: () => false }),
    ToolApprovalError,
  );
  await assert.rejects(
    client.runToolLoop(
      [{ role: "user", content: "time?" }], tools,
      () => new Promise((resolve) => setTimeout(resolve, 100)),
      { approve: () => true, toolTimeoutMs: 5 }),
    ToolTimeoutError,
  );

  class AlwaysToolClient extends NexusClient {
    async chat() {
      const message = {
        role: "assistant",
        content: null,
        tool_calls: [{
          id: "call-loop", type: "function",
          function: { name: "clock", arguments: "{}" },
        }],
      };
      return {
        content: "", finishReason: "tool_calls", model: "stub",
        promptTokens: 1, completionTokens: 1, raw: {}, message,
        toolCalls: [{ id: "call-loop", name: "clock", arguments: {},
                      rawArguments: "{}" }],
      };
    }
  }
  await assert.rejects(
    new AlwaysToolClient({ baseUrl }).runToolLoop(
      [{ role: "user", content: "time?" }], tools,
      () => "ok", { approve: () => true, maxRounds: 2 }),
    ToolLoopLimitError,
  );
});

test("typed API errors", async () => {
  await assert.rejects(
    client.request("POST", "/error", {}),
    (error) => error instanceof NexusAPIError &&
      error.status === 422 &&
      error.errorType === "structured_output_error",
  );
});
