// Opt-in local harness diagnostics; never imported by the production Worker.
import { appendFileSync } from "node:fs";
import type { Miniflare } from "miniflare";
import { channel } from "node:diagnostics_channel";
export function lifecycle(event: string, detail: Record<string, unknown> = {}) {
  const target = process.env.DOMINONLINE_LIFECYCLE_TRACE;
  if (target)
    appendFileSync(
      target,
      JSON.stringify({
        utc: new Date().toISOString(),
        pid: process.pid,
        event,
        ...detail,
      }) + "\n",
    );
}
if (process.env.DOMINONLINE_LIFECYCLE_TRACE) {
  const sockets = new WeakMap<object, string>();
  channel("undici:client:sendHeaders").subscribe((message: any) => {
    const { socket, request } = message;
    if (!String(request.origin).includes("127.0.0.1")) return;
    let id = sockets.get(socket);
    if (!id) {
      id = crypto.randomUUID();
      sockets.set(socket, id);
      const observed = id;
      socket.on("end", () => lifecycle("socket_end", { socket: observed }));
      socket.on("close", (hadError: boolean) =>
        lifecycle("socket_close", {
          socket: observed,
          hadError,
          bytesRead: socket.bytesRead,
          bytesWritten: socket.bytesWritten,
        }),
      );
      socket.on("error", (error: any) =>
        lifecycle("socket_error", { socket: observed, code: error.code }),
      );
    }
    lifecycle("socket_send", {
      socket: id,
      peer: String(request.origin),
      path: String(request.path).split("?")[0],
      localPort: socket.localPort,
      remotePort: socket.remotePort,
      localAddress: socket.localAddress,
      remoteAddress: socket.remoteAddress,
      correlation: /x-master7-correlation:\s*([^\r\n]+)/i.exec(
        String(message.headers),
      )?.[1],
      destroyed: socket.destroyed,
      closeRequested: /connection:\s*close/i.test(String(message.headers)),
      contentLength: /content-length:\s*(\d+)/i.exec(
        String(message.headers),
      )?.[1],
      transferEncoding: /transfer-encoding:\s*([\w-]+)/i.exec(
        String(message.headers),
      )?.[1],
    });
  });
  channel("undici:request:headers").subscribe((message: any) => {
    if (!String(message.request.origin).includes("127.0.0.1")) return;
    lifecycle("http_response_headers", {
      peer: String(message.request.origin),
      path: String(message.request.path).split("?")[0],
      status: message.response.statusCode,
    });
  });
  channel("undici:request:trailers").subscribe((message: any) => {
    if (!String(message.request.origin).includes("127.0.0.1")) return;
    lifecycle("http_response_complete", {
      peer: String(message.request.origin),
      path: String(message.request.path).split("?")[0],
    });
  });
  channel("undici:request:error").subscribe((message: any) => {
    if (String(message.request.origin).includes("127.0.0.1"))
      lifecycle("undici_error", {
        peer: String(message.request.origin),
        path: String(message.request.path).split("?")[0],
        code: message.error.code,
      });
  });
}
export async function tracedFetch(
  runtime: Miniflare,
  url: string,
  options: any,
) {
  if (!process.env.DOMINONLINE_LIFECYCLE_TRACE)
    return runtime.dispatchFetch(url, options);
  const request = crypto.randomUUID(),
    peer = (await runtime.ready).origin,
    path = new URL(url).pathname;
  lifecycle("request_begin", { request, peer, path });
  try {
    const response = await runtime.dispatchFetch(url, {
      ...options,
      headers: { ...options?.headers, "x-master7-correlation": request },
    });
    lifecycle("response", { request, peer, path, status: response.status });
    if (!response.body || response.status === 101) return response;
    // Observe consumption without creating an eager stream reader. In particular,
    // rejected upgrades may have intentionally unconsumed bodies; diagnostics must
    // not start asynchronous body reads that outlive their owning test/runtime.
    for (const method of ["text", "json", "arrayBuffer"] as const) {
      const read = response[method].bind(response);
      Object.defineProperty(response, method, {
        value: async () => {
          try {
            const value = await read();
            lifecycle("body_complete", { request, peer, path, method });
            return value;
          } catch (error) {
            lifecycle("body_error", {
              request,
              peer,
              path,
              method,
              code:
                (error as any)?.cause?.code ??
                (error as any)?.code ??
                (error as Error).name,
            });
            throw error;
          }
        },
      });
    }
    return response;
  } catch (error) {
    lifecycle("request_error", {
      request,
      peer,
      path,
      code: (error as any)?.cause?.code ?? (error as Error).name,
    });
    throw error;
  }
}
