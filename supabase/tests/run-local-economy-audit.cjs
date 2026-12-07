// Runs every migration, then the 2026-11-22 economy audit pgTAP suite, on isolated WASM PostgreSQL.
// A small pgTAP stand-in (no_plan, ok, is, throws_ok, has_table, finish) replaces the
// extension PGlite lacks. No hosted DB is touched.
// Usage: node supabase/tests/run-local-economy-audit.cjs Saved/GoogleSignin/pglite-deps
const fs = require('node:fs');
const path = require('node:path');
const { createRequire } = require('node:module');

const foundation = `
  create role anon nologin;
  create role authenticated nologin;
  create role service_role nologin bypassrls;
  create role authenticator noinherit;
  create schema auth;
  create schema extensions;
  create extension pgcrypto with schema extensions;
  create table auth.users(id uuid primary key, email text, raw_user_meta_data jsonb not null default '{}',
    raw_app_meta_data jsonb not null default '{}', is_anonymous boolean not null default false,
    email_confirmed_at timestamptz, banned_until timestamptz, created_at timestamptz not null default now());
  create table auth.sessions(id uuid primary key default gen_random_uuid(),
    user_id uuid references auth.users(id) on delete cascade, created_at timestamptz not null default now());
  create function auth.jwt() returns jsonb language sql stable as $$
    select coalesce(nullif(current_setting('request.jwt.claims', true), '')::jsonb, '{}'::jsonb)
  $$;
  create function auth.uid() returns uuid language sql stable as $$
    select coalesce(nullif(current_setting('request.jwt.claim.sub', true), ''), auth.jwt() ->> 'sub')::uuid
  $$;
  create function auth.role() returns text language sql stable as $$ select auth.jwt() ->> 'role' $$;
  grant usage on schema auth, extensions to anon, authenticated, service_role;
  grant execute on all functions in schema auth to anon, authenticated, service_role;
`;

const tap = `
  create function extensions.no_plan() returns setof boolean language sql as $$ select true where false $$;
  create function extensions.finish() returns setof text language sql as $$ select 'finish' where false $$;
  create function extensions.ok(boolean, text) returns text language sql as $$
    select case when $1 is true then 'ok - ' else 'not ok - ' end || coalesce($2, '')
  $$;
  create function extensions.is(anyelement, anyelement, text) returns text language sql as $$
    select case when $1 is not distinct from $2 then 'ok - ' || coalesce($3, '')
      else 'not ok - ' || coalesce($3, '') || ' (have ' || coalesce($1::text, 'NULL') || ', want ' || coalesce($2::text, 'NULL') || ')' end
  $$;
  create function extensions.has_table(name, name, text) returns text language sql as $$
    select extensions.ok(to_regclass(quote_ident($1) || '.' || quote_ident($2)) is not null, $3)
  $$;
  create function extensions.throws_ok(text, text, text, text) returns text language plpgsql as $$
  begin
    execute $1;
    return 'not ok - ' || coalesce($4, '') || ' (no error)';
  exception when others then
    if ($2 is null or sqlstate = $2) and ($3 is null or sqlerrm = $3) then return 'ok - ' || coalesce($4, ''); end if;
    return 'not ok - ' || coalesce($4, '') || ' (got ' || sqlstate || ': ' || sqlerrm || ')';
  end $$;
  grant execute on all functions in schema extensions to anon, authenticated, service_role;
`;

async function main() {
  if (!process.argv[2]) throw new Error('Pass the PGlite dependency directory.');
  const dependencyRequire = createRequire(path.join(path.resolve(process.argv[2]), 'package.json'));
  const { PGlite } = dependencyRequire('@electric-sql/pglite');
  const { pgcrypto } = dependencyRequire('@electric-sql/pglite/contrib/pgcrypto');
  const db = new PGlite({ extensions: { pgcrypto } });
  await db.exec(foundation);
  const migrations = path.join(__dirname, '..', 'migrations');
  for (const file of fs.readdirSync(migrations).filter(f => f.endsWith('.sql')).sort()) {
    try {
      await db.exec(fs.readFileSync(path.join(migrations, file), 'utf8').replace(/notify\s+pgrst\s*,\s*'reload schema'\s*;/gi, ''));
    } catch (error) {
      throw new Error(`${file}: ${error.message}`);
    }
  }
  await db.exec(tap);
  let passed = 0, failed = 0;
  for (const suite of ['economy_audit_2026_11_22.sql', 'offline_matches.sql', 'tournament_tick.sql', 'admin_moderation.sql', 'push_notifications.sql', 'quickplay_bots.sql', 'friends_vs_bots.sql', 'wave6_security.sql', 'economy_hardening.sql', 'computer_level_rewards.sql', 'admin_unlock_cosmetics.sql', 'admin_gm_powers.sql', 'sales_price_role.sql']) {
    const sql = fs.readFileSync(path.join(__dirname, suite), 'utf8').replace(/create extension if not exists pgtap[^;]*;/i, '');
    const results = await db.exec(sql);
    for (const result of results)
      for (const row of result.rows)
        for (const value of Object.values(row))
          if (typeof value === 'string' && /^(not )?ok - /.test(value)) {
            if (value.startsWith('not ')) { failed += 1; console.log(`FAIL ${suite}: ${value}`); } else passed += 1;
          }
    await db.exec('rollback; reset role;').catch(() => 0);
  }
  console.log(`${passed} passed, ${failed} failed`);
  process.exitCode = failed || !passed ? 1 : 0;
}

main().catch(error => { console.error(error.message); process.exitCode = 1; });
