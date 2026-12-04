// Streaming NEXUS chat example using the TypeScript/JavaScript SDK.
//
//   node examples/typescript/streaming_chat.mjs

import { NexusAPIError, NexusClient } from "../../sdk/typescript/src/index.js";

const client = new NexusClient({
  baseUrl: process.env.NEXUS_BASE_URL ?? "http://127.0.0.1:8080",
  apiKey: process.env.NEXUS_API_KEY ?? "change-me",
  timeoutMs: 120000,
});

try {
  process.stdout.write("delta: ");
  for await (const delta of client.chatStream(
    [{ role: "user", content: process.env.NEXUS_PROMPT ?? "Once upon a time" }],
    { max_tokens: 8, temperature: 0 },
  )) {
    process.stdout.write(delta);
  }
  process.stdout.write("\n");
} catch (error) {
  if (error instanceof NexusAPIError) {
    console.error(`NEXUS API error ${error.status} (${error.errorType}): ` +
                  error.message);
  } else {
    console.error(error);
  }
  process.exitCode = 1;
}
