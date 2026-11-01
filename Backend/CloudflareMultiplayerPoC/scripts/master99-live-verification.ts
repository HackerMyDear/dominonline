import { resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { ACCEPTANCE_TARGET, parseInput, runAcceptance } from "./master92-staging-remote-acceptance";
import { privacyEvidence, runRoundPrivacy } from "./master99-live-round-privacy";

export async function runVerification(bytes: Uint8Array, privacyOnly = false, runners = {
  acceptance: runAcceptance, privacy: runRoundPrivacy,
}) {
  const result = { schemaVersion: 99, utc: new Date().toISOString(), endpoint: ACCEPTANCE_TARGET.workerUrl,
    projectRef: ACCEPTANCE_TARGET.projectRef, mode: privacyOnly ? "privacy-only" : "combined", status: "FAIL",
    acceptance: null as Awaited<ReturnType<typeof runAcceptance>> | null, privacy: privacyEvidence(), failureCode: "" };
  try {
    // Validate before either child workflow; never write the parsed credentials anywhere.
    const input = parseInput(bytes);
    for (const c of input.credentials) c.email = c.password = "";
    if (!privacyOnly) {
      const copy = Buffer.from(bytes);
      try { result.acceptance = await runners.acceptance(copy); } finally { copy.fill(0); }
      if (result.acceptance.status !== "PASS") { result.failureCode = "acceptance_failed_privacy_skipped"; return result; }
    }
    const copy = Buffer.from(bytes);
    try { result.privacy = await runners.privacy(copy); } finally { copy.fill(0); }
    result.status = result.privacy.status === "PASS" ? "PASS" : "FAIL";
    if (result.status !== "PASS") result.failureCode = "round_privacy_failed";
  } catch { result.failureCode = "input_or_coordinator_failure"; }
  finally { bytes.fill(0); }
  return result;
}

async function cli() {
  const chunks: Buffer[] = []; let bytes: Buffer | undefined;
  try {
    if (process.stdin.isTTY) throw Error("private_stdin_required");
    let count = 0;
    for await (const part of process.stdin) { const chunk = Buffer.from(part); chunks.push(chunk); count += chunk.length; if (count > 32768) throw Error("input_too_large"); }
    const inputBytes = Buffer.concat(chunks); bytes = inputBytes;
    const result = await runVerification(inputBytes, process.argv.includes("--privacy-only"), {
      acceptance: runAcceptance,
      privacy: b => runRoundPrivacy(b, process.argv.includes("--master101") ? { priorMatchId: "3b0d32dfca90416dba616d5ede5cbefd" } : {})
    });
    process.stdout.write(JSON.stringify(result) + "\n"); process.exitCode = result.status === "PASS" ? 0 : 1;
  } finally { bytes?.fill(0); chunks.forEach(c => c.fill(0)); }
}
if (process.argv[1] && resolve(process.argv[1]) === resolve(fileURLToPath(import.meta.url))) void cli().catch(() => {
  // Fixed fallback only. Runtime exceptions, frames, headers and provider bodies are never output.
  process.stdout.write(JSON.stringify({ schemaVersion: 99, status: "FAIL", failureCode: "input_or_coordinator_failure" }) + "\n");
  process.exitCode = 1;
});
