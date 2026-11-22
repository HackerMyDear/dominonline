import { serviceHeaders } from "../supabase/ServiceHeaders";
import { sanitizeTableProps, type TableProps } from "./TableProps";

type ServiceEnv = { SUPABASE_URL?: string; SUPABASE_SERVICE_ROLE_KEY?: string };

/** Service-only public RPCs. Cosmetic failures never escape into gameplay. */
async function verify(env: ServiceEnv, rpc: string, body: unknown, fetchImpl: typeof fetch): Promise<unknown> {
  if (!env.SUPABASE_URL || !env.SUPABASE_SERVICE_ROLE_KEY) return null;
  const abort = new AbortController();
  const timeout = setTimeout(() => abort.abort(), 3000);
  try {
    const endpoint = new URL(`/rest/v1/rpc/${rpc}`, env.SUPABASE_URL);
    if (endpoint.protocol !== "https:") return null;
    const response = await fetchImpl(endpoint, {
      method: "POST", signal: abort.signal,
      headers: serviceHeaders(env.SUPABASE_SERVICE_ROLE_KEY), body: JSON.stringify(body),
    });
    return response.ok ? await response.json() : null;
  } catch {
    return null;
  } finally {
    clearTimeout(timeout);
  }
}

export async function verifyTableProps(env: ServiceEnv, user: string,
  input: Partial<Record<keyof TableProps, unknown>> | undefined, fetchImpl: typeof fetch = fetch): Promise<TableProps> {
  const props = sanitizeTableProps(input);
  const keys = Object.values(props).filter(Boolean);
  if (!keys.length) return props;
  const result = await verify(env, "verify_table_props", { p_user: user, p_keys: keys }, fetchImpl);
  const owned = new Set(Array.isArray(result) && result.every(k => typeof k === "string") ? result : []);
  return { drink: owned.has(props.drink) ? props.drink : "",
    snack: owned.has(props.snack) ? props.snack : "", hookah: owned.has(props.hookah) ? props.hookah : "" };
}

export async function verifyTableGift(env: ServiceEnv, sender: string, event: string, itemKey: string,
  fetchImpl: typeof fetch = fetch): Promise<boolean> {
  return await verify(env, "verify_table_gift", { p_sender: sender, p_event: event, p_item_key: itemKey }, fetchImpl) === true;
}
