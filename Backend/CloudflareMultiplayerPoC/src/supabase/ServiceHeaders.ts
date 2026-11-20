// Headers for Worker → Supabase calls made with the service key.
// Legacy service_role keys are JWTs and go in both headers. The newer `sb_secret_...` keys are
// not JWTs: Supabase accepts them only in `apikey` and refuses them as a Bearer token (401).
// https://supabase.com/docs/guides/getting-started/api-keys
export function serviceHeaders(key: string): Record<string, string> {
  const headers: Record<string, string> = { apikey: key, "content-type": "application/json" };
  if (key.startsWith("eyJ")) headers.authorization = `Bearer ${key}`;
  return headers;
}
