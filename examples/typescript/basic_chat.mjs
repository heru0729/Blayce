// Basic NEXUS chat example using the TypeScript/JavaScript SDK.
// Requires a running NEXUS API Server; no model is downloaded or started.
//
//   node examples/typescript/basic_chat.mjs

import { NexusAPIError, NexusClient } from "../../sdk/typescript/src/index.js";

const client = new NexusClient({
  baseUrl: process.env.NEXUS_BASE_URL ?? "http://127.0.0.1:8080",
  apiKey: process.env.NEXUS_API_KEY ?? "change-me",
  timeoutMs: 120000,
});

try {
  const health = await client.health();
  console.log("health:", health.status);
  const result = await client.chat(
    [{ role: "user", content: process.env.NEXUS_PROMPT ?? "Once upon a time" }],
    { max_tokens: 16, temperature: 0 },
  );
  console.log("finish:", result.finishReason);
  console.log("text:", result.content);
} catch (error) {
  if (error instanceof NexusAPIError) {
    console.error(`NEXUS API error ${error.status} (${error.errorType}): ` +
                  error.message);
  } else {
    console.error(error);
  }
  process.exitCode = 1;
}
