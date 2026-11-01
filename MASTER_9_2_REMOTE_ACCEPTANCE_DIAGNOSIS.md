# MASTER 9.2 remote acceptance diagnosis

An earlier run failed locally while reading private stdin before its first HTTP request; the latest run reached the room snapshot phase. No deployed Worker change is indicated by either failure. The latest live run remains partial: ticket, WSS, reconnect and independent-network acceptance have not been measured.

## Evidence and root cause

The original `Saved/Master9_2/staging-remote-acceptance.json`, timestamped `2026-10-19T10:31:17.707Z`, has no health, missing-bearer, invalid-JWT or cleanup entries. In the original implementation, `inputFromStdin()` ran before the network/check/cleanup block. Only that early failure path produces this evidence shape. This rules out a room, ticket, WSS or reconnect assertion as the cause of that particular result.

A local Windows PowerShell 5.1 stdin defect was reproduced with non-secret fixtures: .NET Framework creates redirected StandardInput using Console.InputEncoding, and the StreamWriter can prepend its encoding preamble even when subsequent data is written through BaseStream. With a UTF-8 BOM console encoding, the original JSON.parse(Buffer.toString('utf8')) rejects the leading BOM. A UTF-16 console preamble also corrupts the intended UTF-8 input. The original ASCII fixture passes. The previous compatibility fixture's TextDecoder silently consumed a UTF-8 BOM, masking the mismatch with the acceptance parser.

The old report discarded the exception and did not record the operator's console encoding. Therefore the exact historical exception cannot be recovered: the pre-network input phase is confirmed; BOM handling is the reproduced local defect, rather than a proven historical exception. The public staging configuration pins and four UUIDs match the runner. A fresh private rerun will now identify any remaining failure by safe phase and code.

The later live run reached `room_snapshot` and failed on player 1 after four login successes and room creation. Inspection of the Worker and Unreal protocol shows the exact mismatch: `POST /matches/{id}/join` records membership but does not assign a seat. Until `select_seat`, the Worker correctly returns `payload.seat: null`, four `public.players` entries with `seat: null`, `handCounts: [0,0,0,0]`, and an empty caller hand. The acceptance assertion incorrectly required player seats `0..3` and `payload.seat === playerIndex`. The four joins did complete: the runner received successful join acknowledgements before requesting snapshots. Unreal already accepts nullable seats and rejects a non-empty hand when the caller is unseated. This is a test-runner assertion defect, not a Worker or client protocol defect.

Original source and the earlier sanitized failed evidence are retained in `Saved/Master9_2/AcceptanceDiagnosis-ba6f90bbf49143149be7fe776c46d911/` (archived SHA-256 `C04ABB9A6FE62F4493A4F3FE322142B3DB9D2B61BFF3E69300CD544EC10B6C77`). The current live room-snapshot evidence remains unchanged at SHA-256 `9F0E99C470B1EAD1D79843896B6315DDEAAFBA265F4D90268294EBB9E7222048`.

## Local changes

- `tools/run_master92_remote_acceptance.ps1`: checks exact public staging pins and dependencies before prompting; retains hidden email/password entry; sends credentials only through private stdin; saves and displays schema-filtered evidence. Launcher configuration, credential input, process start/transport/timeout and invalid child output now have fixed safe codes. A timed-out or unreadable child result records cleanup as UNRESOLVED.
- `tools/master92_private_stdin.ps1`: shared BOM-free UTF-8 process transport. Uses StandardInputEncoding only where supported; on Windows PowerShell 5.1 temporarily sets Console.InputEncoding while creating the redirected stdin writer and restores it immediately. Clears input bytes, captures and discards stderr, bounds process/drain waits, and disposes the process. Arguments contain only the public script path/options.
- `tools/master92_acceptance_evidence.ps1`: rebuilds reports from fixed phase/category/code/check allowlists and bounded integer metadata. Arbitrary child fields, exception text, messages, provider bodies, headers and tokens cannot enter the saved report or terminal output. Enforces result consistency and rejects malformed schemas.
- `Backend/CloudflareMultiplayerPoC/scripts/master92-staging-remote-acceptance.ts`: strict UTF-8 parsing with UTF-8 BOM tolerance, bounded stdin/response sizes, explicit phase and player progress, and separate input/authentication/network-TLS/Worker-response/runtime/assertion classifications. Error messages and stacks are never serialized. HTTPS certificate verification and redirect rejection remain enabled. Real four-account sign-in, authorization, room creation/join, tickets, replay rejection, WSS, ping/pong and reconnect checks remain required. Snapshot validation now accepts the documented unseated lobby state while still requiring four members, nullable caller seat, empty hand and zero hand counts there; a fully seated state remains checked per seat and own hand count.
- The runner's later snapshot assertion also needed correction: the actual private contract is `payload.public.players`, `payload.seat`, `payload.hand`; public players intentionally omit account UUIDs. Checks now require the correct per-account seat, four public seats, matching own hand count and no public hands. This fixes a second local defect that the original run had not reached.
- Cleanup now tracks sessions acquired for a mistyped account, known rooms from malformed success replies, and attempted joins. It closes sockets, leaves members and logs out only newly acquired local sessions. No-resource cleanup stays NOT TESTED; unknown resource outcomes are UNRESOLVED. Cleanup failures preserve the primary failure and expose their own safe phases separately. Initial WSS snapshots are captured before the open event; close/error waits are bounded.
- Offline regressions are in `Backend/CloudflareMultiplayerPoC/test/master92-acceptance.test.ts`, `tools/tests/verify_master92_acceptance_stdin.ps1`, `tools/tests/verify_master92_acceptance_evidence.ps1` and `tools/tests/verify_master92_acceptance_launcher.ps1`, with `tools/tests/read_master92_acceptance_stdin_fixture.mjs` as the stdin child fixture.

Credential strings are held in memory only and references are cleared after use; this does not claim that immutable managed strings can be securely zeroed. Passwords, JWTs, refresh tokens and private keys are never deliberately printed or persisted.

## Verification

- PASS: TypeScript `npm run check`.
- PASS: acceptance fixtures, 15/15. Injected transports make no external requests. Cover BOM/non-ASCII input, invalid UTF-8/JSON/pins, DNS/TLS/timeouts, rejected or wrong-account authentication, malformed successful authentication, Worker errors, documented four-member unseated lobby snapshots, fully seated private snapshots, rejection of opponent hand fields, rejected/closed WSS, runtime faults, cleanup and primary-failure preservation. Fixture credential/token markers do not appear in evidence.
- PASS: final broader local backend regression, `node --import tsx --test test/*.test.ts`, 111/111. Uses existing local native rule fixtures; no Android or Unreal build was run.
- PASS: PowerShell syntax on Windows PowerShell 5.1.26100.9711 and PowerShell 7.6.5.
- PASS: private stdin fixtures on both shells under ASCII, UTF-8 BOM and UTF-16 BOM console settings, including four-account JSON with non-ASCII text, restored console settings, cleared byte arrays, discarded stderr, safe failed start and bounded timeout.
- PASS: 69 evidence-filter assertions on each shell, including malformed JSON, strict object/array shapes, counters/enums, inconsistent PASS results and secret-marker suppression.
- PASS: nine launcher integration cases on each shell, using the copied actual launcher and real sanitizer with a stub process helper. Cover PASS, classified authentication failure, tainted output, non-JSON output, invalid schema, timeout, failed start, transport failure and exit mismatch. Each case verifies four fake accounts/eight hidden prompts, safe public arguments and sanitized saved output. Node/HTTP/WSS are never invoked by these integration fixtures, and the actual failed evidence hash remains unchanged.
- FAIL, original run: generic pre-network local input failure; retained without rewriting it as a remote result.
- NOT TESTED by this diagnosis: live Worker ticket, WSS, reconnect and independent-network gameplay acceptance. Real four-account sign-in, room creation, four joins, room-leave cleanup and temporary-session logout did run in the latest private attempt; the snapshot assertion stopped the run before the later checks. Prior standalone staging-login evidence is separate from this acceptance run.
- No Worker deployment, production/pilot mutation, Supabase mutation, Android build, APK packaging or installation was performed.

## Next action

From Windows PowerShell 5.1 or PowerShell 7, run:

```powershell
Set-Location 'C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline'
.\tools\run_master92_remote_acceptance.ps1
```

Enter each of the four staging accounts only into the local hidden prompts. Do not include credentials in command arguments or chat. The rerun replaces `Saved/Master9_2/staging-remote-acceptance.json` with sanitized evidence. If it fails, its `failure.phase`, `category`, `code`, optional HTTP status/player index and cleanup state identify the next action without exposing credentials. UNRESOLVED cleanup must be reviewed before repeating room creation. No staging Worker change has been proposed or applied for this local runner failure.
