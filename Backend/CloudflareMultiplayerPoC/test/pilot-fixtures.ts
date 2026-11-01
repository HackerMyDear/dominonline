// Synthetic identities and a public test-only key; never production credentials.
export const users = [1, 2, 3, 4].map(
  (i) => `00000000-0000-4000-8000-${i.toString().padStart(12, "0")}`,
);
export const pilotBindings = {
  PILOT_ENABLED: "true",
  PILOT_ALLOWLIST: JSON.stringify(users),
  PILOT_IP_HASH_KEY: "fixture-only-public-key-not-for-production-12345",
  PILOT_MAX_ACTIVE_MATCHES: "1",
};
