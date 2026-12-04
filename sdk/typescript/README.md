# NEXUS TypeScript / JavaScript SDK (development)

Dependency-free ESM client for Node.js 18+ and modern browsers with `fetch`.

```js
import { NexusClient } from "@nexus/local-client";

const client = new NexusClient({
  baseUrl: "http://127.0.0.1:8080",
  apiKey: "secret",
  timeoutMs: 120000,
});

const result = await client.chat(
  [{ role: "user", content: "Hello" }],
  { max_tokens: 64 },
);
console.log(result.content);

for await (const delta of client.chatStream(
  [{ role: "user", content: "Hello" }],
)) {
  process.stdout.write(delta);
}
```

## Feature status

| Feature | Status |
|---|---|
| Health, models, model status | Available |
| Chat completions | Available |
| Streaming chat | Available |
| Embeddings | Available only with `--embeddings pooled` on the server |
| Sessions | In-memory by default; server `--session-dir` enables persistence |
| Structured output | Passed through to the server; validated after generation |
| Tool calls | Available as prompt-based JSON tool calls |
| Tool execution | Caller-supplied executor, explicit approval required |
| Model load/unload/cancel | Available with the owning NEXUS server |
| MCP | Implemented as a separate stdio server in `mcp/` |

## Tool calls

The server never executes a model-requested tool. Inspect the returned calls,
approve them, execute them in your application, and send the real result back.

```js
const tools = [{
  type: "function",
  function: {
    name: "clock",
    description: "Read the local clock",
    parameters: {
      type: "object",
      properties: { zone: { type: "string" } },
      required: ["zone"],
    },
  },
}];

const result = await client.chat(
  [{ role: "user", content: "What time is it in UTC?" }],
  { tools },
);

if (result.finishReason === "tool_calls") {
  for (const call of result.toolCalls) {
    console.log(call.id, call.name, call.arguments);
  }
}
```

`runToolLoop` is the bounded convenience path. It requires `approve` and does
nothing unless every call is approved. Timeouts apply per tool execution.

```js
const loop = await client.runToolLoop(
  [{ role: "user", content: "What time is it in UTC?" }],
  tools,
  async (call) => ({ zone: call.arguments.zone, time: "12:00" }),
  {
    approve: (call) => confirm(`Run ${call.name}?`),
    maxRounds: 4,
    toolTimeoutMs: 30000,
  },
);
console.log(loop.chat.content);
```

## Retry and cancellation

GET requests can be retried without side effects:

```js
const models = await client.models({
  retry: { maxAttempts: 2, baseDelayMs: 250, maxDelayMs: 2000 },
  signal: abortController.signal,
});
```

POST generation requests are not retried by default. A retry can duplicate
generation, so opt in deliberately with `retry.methods`.

## Errors

- `NexusAPIError`: HTTP/API error with `status`, `errorType`, `body`
- `NexusTimeoutError`: client request timeout
- `NexusAbortError`: caller aborted with `AbortSignal`
- `ToolApprovalError`, `ToolExecutionError`, `ToolTimeoutError`,
  `ToolCancelledError`, `ToolLoopLimitError`

## Test and local package

```powershell
cd sdk/typescript
npm test
npm run pack:local
```

The package has no runtime dependencies. `npm run pack:local` writes a `.tgz`
under `sdk/typescript/dist/` for local installation. The package is not
published.
