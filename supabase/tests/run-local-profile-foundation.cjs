// Offline SQL/role validation with embedded PostgreSQL, not Supabase Auth HTTP.
// Install @electric-sql/pglite@0.5.8 in a temporary directory, then pass that
// directory as argv[2]. No dependency or database is added to the Unreal project.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { createRequire } = require('node:module');

async function main() {
  if (!process.argv[2]) throw new Error('Pass the temporary PGlite installation directory.');
  const dependencyDir = path.resolve(process.argv[2]);
  const tempRequire = createRequire(path.join(dependencyDir, 'package.json'));
  const packageInfo = JSON.parse(fs.readFileSync(
    path.join(dependencyDir, 'node_modules', '@electric-sql', 'pglite', 'package.json'), 'utf8'));
  assert.equal(packageInfo.version, '0.5.8');
  const { PGlite } = tempRequire('@electric-sql/pglite');
  const db = new PGlite();
  try {
    // Model only the managed objects this migration uses. Supabase's GoTrue,
    // PostgREST, hosted grants, advisors, and migration history are not simulated.
    await db.exec(`
      create role anon;
      create role authenticated;
      create role service_role bypassrls;
      create role supabase_auth_admin noinherit;
      create schema auth authorization supabase_auth_admin;
      grant usage on schema auth, public to anon, authenticated, service_role;
      create table auth.users (
        id uuid primary key,
        email text,
        raw_user_meta_data jsonb
      );
      alter table auth.users owner to supabase_auth_admin;
      create function auth.uid() returns uuid language sql stable
      set search_path = '' as $$
        select coalesce(
          nullif(current_setting('request.jwt.claim.sub', true), ''),
          nullif(current_setting('request.jwt.claims', true), '')::jsonb ->> 'sub'
        )::uuid;
      $$;
      alter default privileges in schema public
        grant all on tables to anon, authenticated, service_role;
      alter default privileges
        grant execute on functions to anon, authenticated, service_role;
    `);

    const migrationDir = path.join(__dirname, '..', 'migrations');
    const migrations = fs.readdirSync(migrationDir).filter(name => name.endsWith('_auth_profile_foundation.sql'));
    assert.equal(migrations.length, 1, 'Expected one foundation migration.');
    await db.exec(fs.readFileSync(path.join(migrationDir, migrations[0]), 'utf8'));
    const version = await db.query('select version() as version');
    console.log(version.rows[0].version);
    console.log('Applied locally: ' + migrations[0]);

    const results = await db.exec(fs.readFileSync(path.join(__dirname, 'profile_foundation.sql'), 'utf8'));
    const checks = results.flatMap(result => result.rows || [])
      .flatMap(row => Object.values(row)).filter(value => typeof value === 'string' && value.startsWith('PASS:'));
    assert.ok(checks.length >= 50, 'Expected at least 50 successful checks.');
    checks.forEach(check => console.log(check));
    const cleanup = await db.query(`
      select (select count(*) from auth.users)::int as auth_rows,
             (select count(*) from public.profiles)::int as profile_rows,
             to_regclass('pg_temp.dominonline_test_users') as fixture_table;
    `);
    assert.equal(cleanup.rows[0].auth_rows, 0);
    assert.equal(cleanup.rows[0].profile_rows, 0);
    assert.equal(cleanup.rows[0].fixture_table, null);
    console.log('PASS: Fixture rows and temporary objects are absent after rollback');
    await db.exec(fs.readFileSync(path.join(__dirname, '..', 'verify_profile_foundation.sql'), 'utf8'));
    console.log('PASS: Read-only schema/privilege verification executes successfully');
    console.log('Local checks passed: ' + (checks.length + 2));
    console.log('Remote application, hosted advisors, and Auth HTTP signup remain unverified.');
  } finally {
    await db.close();
  }
}

main().catch(error => {
  console.error('Validation failed: ' + error.message + (error.code ? ' [SQLSTATE ' + error.code + ']' : ''));
  process.exitCode = 1;
});
