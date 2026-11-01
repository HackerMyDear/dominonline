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
        raw_user_meta_data jsonb not null default '{}'::jsonb,
        raw_app_meta_data jsonb not null default '{}'::jsonb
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
    const foundation = fs.readdirSync(migrationDir).filter(name => name.endsWith('_auth_profile_foundation.sql'));
    const google = fs.readdirSync(migrationDir).filter(name => name.endsWith('_google_oauth_profile_contract.sql'));
    assert.equal(foundation.length, 1, 'Expected one profile foundation migration.');
    assert.equal(google.length, 1, 'Expected one Google OAuth profile migration.');
    await db.exec(fs.readFileSync(path.join(migrationDir, foundation[0]), 'utf8'));
    await db.exec(fs.readFileSync(path.join(migrationDir, google[0]), 'utf8'));

    const results = await db.exec(fs.readFileSync(path.join(__dirname, 'google_oauth_profile.sql'), 'utf8'));
    const checks = results.flatMap(result => result.rows || [])
      .flatMap(row => Object.values(row)).filter(value => typeof value === 'string' && value.startsWith('PASS:'));
    assert.equal(checks.length, 4);
    checks.forEach(check => console.log(check));
    const cleanup = await db.query(`
      select (select count(*) from auth.users)::int as auth_rows,
             (select count(*) from public.profiles)::int as profile_rows,
             to_regclass('pg_temp.google_profile_fixtures') as fixture_table;
    `);
    assert.equal(cleanup.rows[0].auth_rows, 0);
    assert.equal(cleanup.rows[0].profile_rows, 0);
    assert.equal(cleanup.rows[0].fixture_table, null);
    console.log('PASS: Google OAuth fixtures rolled back without residue');
    console.log('Remote migration application and hosted Auth HTTP remain unverified.');
  } finally {
    await db.close();
  }
}

main().catch(error => {
  console.error('Validation failed: ' + error.message + (error.code ? ' [SQLSTATE ' + error.code + ']' : ''));
  process.exitCode = 1;
});
