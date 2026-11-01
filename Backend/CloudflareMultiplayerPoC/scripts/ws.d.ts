declare module "ws" {
  type Options = { headers?: Record<string, string> };
  export default class WebSocket {
    static readonly CLOSED: number;
    readonly readyState: number;
    constructor(address: string, options?: Options);
    once(event: "open", listener: () => void): this;
    once(event: "error", listener: () => void): this;
    once(event: "close", listener: () => void): this;
    off(event: "error", listener: () => void): this;
    on(event: "message", listener: (data: unknown) => void): this;
    on(event: "error", listener: () => void): this;
    close(): void;
    terminate(): void;
  }
}
