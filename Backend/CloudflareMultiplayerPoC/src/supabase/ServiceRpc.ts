import { serviceHeaders } from "./ServiceHeaders";

type ServiceEnv = {
  SUPABASE_URL?: string;
  SUPABASE_SERVICE_ROLE_KEY?: string;
};

/** PostgREST entry points must be service-only wrappers around the private RPCs. */
export async function serviceRpc(
  env: ServiceEnv,
  name: string,
  args: object,
  fetchImpl: typeof fetch = fetch,
): Promise<Response> {
  if (!env.SUPABASE_URL || !env.SUPABASE_SERVICE_ROLE_KEY)
    throw Error("supabase_service_unavailable");
  const endpoint = new URL("/rest/v1/rpc/" + name, env.SUPABASE_URL);
  if (endpoint.protocol !== "https:") throw Error("supabase_https_required");
  const response = await fetchImpl(endpoint, {
    method: "POST",
    headers: serviceHeaders(env.SUPABASE_SERVICE_ROLE_KEY),
    body: JSON.stringify(args),
    signal: AbortSignal.timeout(5000),
    redirect: "manual",
  });
  if (!response.ok) {
    await response.body?.cancel();
    throw Error("supabase_rpc_failed");
  }
  return response;
}
