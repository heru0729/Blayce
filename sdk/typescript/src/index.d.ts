export type JsonValue =
  | null
  | boolean
  | number
  | string
  | JsonValue[]
  | { [key: string]: JsonValue };

export interface RetryOptions {
  maxAttempts?: number;
  baseDelayMs?: number;
  maxDelayMs?: number;
  methods?: string[];
}

export interface RequestOptions {
  signal?: AbortSignal;
  timeoutMs?: number;
  retry?: RetryOptions | boolean;
}

export interface ToolCall {
  id: string;
  name: string;
  arguments: Record<string, unknown>;
  rawArguments: string;
}

export interface ChatMessage {
  role: "system" | "user" | "assistant" | "tool" | string;
  content?: string | null;
  name?: string;
  tool_call_id?: string;
  tool_calls?: Array<Record<string, unknown>>;
  [key: string]: unknown;
}

export interface ToolDefinition {
  type: "function";
  function: {
    name: string;
    description?: string;
    parameters?: Record<string, unknown>;
  };
}

export interface ToolChoiceFunction {
  type: "function";
  function: { name: string };
}

export type ToolChoice = "auto" | "none" | "required" | ToolChoiceFunction;

export interface ChatOptions extends RequestOptions {
  model?: string;
  tools?: ToolDefinition[];
  toolChoice?: ToolChoice;
  parallelToolCalls?: boolean;
  maxToolCalls?: number;
  temperature?: number;
  top_p?: number;
  top_k?: number;
  seed?: number;
  max_tokens?: number;
  stop?: string | string[];
  [key: string]: unknown;
}

export interface ChatResult {
  content: string;
  finishReason: string;
  model: string;
  promptTokens: number;
  completionTokens: number;
  raw: Record<string, unknown>;
  message: Record<string, unknown>;
  toolCalls: ToolCall[];
}

export interface ToolExecution {
  call: ToolCall;
  result: unknown;
  durationMs: number;
  error: string;
}

export interface ToolLoopResult {
  chat: ChatResult;
  messages: ChatMessage[];
  executions: ToolExecution[];
}

export type ToolExecutor = (call: ToolCall) => unknown | Promise<unknown>;
export type ToolApproval = (call: ToolCall) => boolean | Promise<boolean>;

export interface ToolLoopOptions extends ChatOptions {
  approve?: ToolApproval;
  maxRounds?: number;
  toolTimeoutMs?: number;
}

export interface NexusClientOptions {
  baseUrl?: string;
  apiKey?: string | null;
  timeoutMs?: number;
  fetch?: typeof fetch;
}

export class NexusAPIError extends Error {
  constructor(status: number, message: string, errorType?: string,
              body?: unknown);
  status: number;
  errorType: string;
  body: unknown;
}

export class NexusTimeoutError extends NexusAPIError {}
export class NexusAbortError extends NexusAPIError {}

export class ToolError extends Error {}
export class ToolApprovalError extends ToolError {
  call: ToolCall;
}
export class ToolExecutionError extends ToolError {
  call: ToolCall;
}
export class ToolTimeoutError extends ToolError {
  call: ToolCall;
  timeoutMs: number;
}
export class ToolCancelledError extends ToolError {}
export class ToolLoopLimitError extends ToolError {
  rounds: number;
  last: ChatResult | null;
}

export function assistantToolMessage(result: ChatResult): ChatMessage;
export function toolResultMessage(
  call: ToolCall | string,
  content: unknown
): ChatMessage;
export function normalizeToolCall(value: Record<string, unknown>): ToolCall;
export function executeToolWithTimeout(
  executor: ToolExecutor,
  call: ToolCall,
  timeoutMs: number,
  signal?: AbortSignal
): Promise<unknown>;

export class NexusClient {
  constructor(options?: NexusClientOptions | string);
  baseUrl: string;
  apiKey: string | null;
  timeoutMs: number;

  request<T = unknown>(
    method: string,
    path: string,
    body?: Record<string, unknown> | null,
    options?: RequestOptions
  ): Promise<T>;

  health(options?: RequestOptions): Promise<Record<string, unknown>>;
  models(options?: RequestOptions): Promise<Record<string, unknown>>;
  model(modelId: string, options?: RequestOptions): Promise<Record<string, unknown>>;
  modelStatus(modelId: string, options?: RequestOptions): Promise<Record<string, unknown>>;
  loadModel(path: string, options?: RequestOptions): Promise<Record<string, unknown>>;
  unloadModel(options?: RequestOptions): Promise<Record<string, unknown>>;
  cancelModelLoad(options?: RequestOptions): Promise<Record<string, unknown>>;

  chat(messages: ChatMessage[], options?: ChatOptions): Promise<ChatResult>;
  chatStream(messages: ChatMessage[], options?: ChatOptions): AsyncGenerator<string, void, unknown>;

  embeddings(
    input: string | string[],
    options?: RequestOptions & { model?: string }
  ): Promise<Record<string, unknown>>;

  createSession(options?: RequestOptions & {
    model?: string;
    systemPrompt?: string;
  }): Promise<Record<string, unknown>>;
  sessions(options?: RequestOptions): Promise<Record<string, unknown>>;
  session(sessionId: string, options?: RequestOptions): Promise<Record<string, unknown>>;
  addMessage(
    sessionId: string,
    role: string,
    content: string,
    options?: RequestOptions
  ): Promise<Record<string, unknown>>;
  sessionChat(
    sessionId: string,
    prompt: string,
    options?: RequestOptions & { maxTokens?: number; [key: string]: unknown }
  ): Promise<Record<string, unknown>>;
  deleteSession(sessionId: string, options?: RequestOptions): Promise<Record<string, unknown>>;

  runToolLoop(
    messages: ChatMessage[],
    tools: ToolDefinition[],
    executor: ToolExecutor,
    options?: ToolLoopOptions
  ): Promise<ToolLoopResult>;
}
