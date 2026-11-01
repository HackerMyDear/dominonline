// Non-secret transport fixture. It never imports network/authentication code.
const mode = process.argv[2] ?? "read";
if (mode === "timeout") {
  process.stdin.resume();
  setTimeout(() => {}, 30000);
} else if (mode === "stderr") {
  process.stdin.resume();
  process.stderr.write("fixture_stderr_should_be_withheld\n");
  process.stdout.write("private_stdin_stderr_fixture_PASS\n");
  process.exitCode = 9;
} else {
  const chunks = [];
  for await (const chunk of process.stdin) chunks.push(Buffer.from(chunk));
  const bytes = Buffer.concat(chunks);
  try {
    // Deliberately use JSON.parse on Buffer.toString, as the original acceptance
    // runner did. This fails if the parent leaks any StreamWriter preamble.
    const value = JSON.parse(bytes.toString("utf8"));
    const accented = "Azeri: \u015f\u0259f\u0259q / emoji: \ud83c\udfb2";
    if (
      value.fixture !== accented ||
      !Array.isArray(value.credentials) ||
      value.credentials.length !== 4 ||
      value.credentials.some(
        (entry, index) =>
          entry.expectedUserId !== `fixture-user-${index + 1}` ||
          entry.email !== `fixture-player-${index + 1}@example.invalid` ||
          entry.password !== 'fixture-"quotes"\\slash\n' + accented,
      )
    ) throw new Error("fixture_mismatch");
    process.stdout.write("private_stdin_fixture_PASS\n");
  } catch {
    process.stdout.write("private_stdin_fixture_FAIL\n");
    process.exitCode = 2;
  } finally {
    bytes.fill(0);
    for (const chunk of chunks) chunk.fill(0);
  }
}
