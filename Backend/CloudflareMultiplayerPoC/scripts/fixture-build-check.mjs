// A normal Wrangler deploy of the permissive fixture fails at build time.
if (process.env.DOMINONLINE_LOCAL_FIXTURE_BUILD !== "loopback-dev-only")
  throw Error(
    "Test-only entrypoint blocked. Use npm run fixture:dev; never deploy wrangler.test.jsonc.",
  );
