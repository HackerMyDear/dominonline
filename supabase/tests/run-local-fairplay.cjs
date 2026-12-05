const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { createRequire } = require('node:module');
// Usage: node supabase/tests/run-local-fairplay.cjs Saved/GoogleSignin/pglite-deps
// "Ədalətli stol" (20261202400000_fair_play.sql) on top of EVERY migration: AFK / left verdicts, win-trading and
// alt-farming patterns, no false positives for friends, reliability badges, quick play tier, admin flags, privacy.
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

async function main() {
  if (!process.argv[2]) throw new Error('Pass the PGlite dependency directory.');
  const req = createRequire(path.join(path.resolve(process.argv[2]), 'package.json'));
  const { PGlite } = req('@electric-sql/pglite');
  const { pgcrypto } = req('@electric-sql/pglite/contrib/pgcrypto');
  const db = new PGlite({ extensions: { pgcrypto } });
  const q = async (sql, args = []) => (await db.query(sql, args)).rows;
  const id = n => `00000000-0000-4000-8000-${String(n).padStart(12, '0')}`;
  async function login(n, role = 'authenticated') {
    await db.exec('reset role');
    await db.query("select set_config('request.jwt.claims', '', false)");
    await db.query("select set_config('request.jwt.claim.sub', $1, false)", [n ? id(n) : '']);
    await db.exec(`set role ${role}`);
  }
  let matchNo = 0;
  const clean = () => ({ autoPlays: 1, manualPlays: 40, awayMs: 0, disconnects: 0, leftAtEnd: false });
  // seats: four user numbers in seat order; fp: per-seat overrides (or null to omit the fairPlay block).
  async function record(seats, winner, fp = {}, extra = {}) {
    const hex = (++matchNo).toString(16).padStart(32, 'a');
    const players = seats.map((n, seat) => ({ userId: id(n), seat, team: seat % 2 }));
    const payload = { schema: 1, matchId: hex, finalizationId: `${hex}:final:v1`, winner, completedAt: 1762200000000, players, ...extra };
    if (fp !== null)
      payload.fairPlay = { v: 1, durationMs: 1800000,
        seats: players.map(p => ({ seat: p.seat, userId: p.userId, ...clean(), ...(fp[p.seat] ?? {}) })) };
    await login(0, 'service_role');
    const r = (await q('select public.record_online_match_result($1) r', [payload]))[0].r;
    return { ...r, hex, payload };
  }
  const afk = { autoPlays: 30, manualPlays: 3 };
  const left = { autoPlays: 4, manualPlays: 20, awayMs: 600000, disconnects: 1, leftAtEnd: true };
  const asPg = () => login(0, 'postgres');
  const flags = async (kind) => { await asPg();
    return q('select user_id, severity, hits, status from dominonline_private.fair_play_flags where kind=$1 order by user_id', [kind]); };
  const tier = async n => { await login(0, 'service_role'); return (await q('select public.get_quickplay_reliability($1) r', [id(n)]))[0].r.tier; };

  try {
    await db.exec(foundation);
    const dir = path.join(__dirname, '..', 'migrations');
    for (const file of fs.readdirSync(dir).filter(f => f.endsWith('.sql')).sort()) {
      try { await db.exec(fs.readFileSync(path.join(dir, file), 'utf8')); }
      catch (e) { throw new Error(`${file}: ${e.message}`); }
    }
    for (let n = 1; n <= 60; n++)
      await q('insert into auth.users(id,email,raw_user_meta_data) values($1,$2,$3)',
        [id(n), `fair${n}@example.invalid`, { username: `fair${n}`, display_name: `Fair ${n}` }]);
    // Established accounts by default; alt-farming tests make some accounts young again.
    await q("update auth.users set created_at = now() - interval '90 days'");
    await q("insert into public.user_roles(user_id, role) values($1, 'admin') on conflict(user_id) do update set role='admin'", [id(60)]);

    // 1. Clean match: recorded, rated, rewarded, telemetry stored, no withheld key.
    let r = await record([1, 2, 3, 4], 0);
    assert.equal(r.recorded, true); assert.equal(r.rated, true); assert.equal(r.rewarded, true);
    assert.equal(r.fair_play_withheld, undefined);
    await asPg();
    assert.equal((await q('select count(*)::int n from dominonline_private.fair_play_match_stats'))[0].n, 4);
    assert.equal((await q('select count(*)::int n from dominonline_private.online_match_participants'))[0].n, 4);
    console.log('PASS: clean match is recorded, rated and rewarded; telemetry stored; participants intact');

    // 2. AFK loser and a player who left: only they lose the reward.
    r = await record([5, 6, 7, 8], 0, { 1: afk, 3: left });
    assert.deepEqual(r.fair_play_withheld, { [id(6)]: 'afk', [id(8)]: 'left' });
    assert.ok(r.unpaid_users.includes(id(6)) && r.unpaid_users.includes(id(8)));
    assert.ok(!r.unpaid_users.includes(id(5)) && !r.unpaid_users.includes(id(7)));
    assert.equal(r.rated, true, 'one thrown match does not unrate');
    console.log('PASS: AFK and left seats are not rewarded; the players who stayed are');

    // 3. No false positives: a short network blip and a slow but present player keep their reward.
    r = await record([9, 10, 11, 12], 1, {
      0: { autoPlays: 3, manualPlays: 40, awayMs: 30000, disconnects: 2, leftAtEnd: true },
      2: { autoPlays: 5, manualPlays: 2 } });
    assert.equal(r.fair_play_withheld, undefined);
    console.log('PASS: brief disconnect at the end and < 6 auto plays are not penalised');

    // 4. Friends who play a lot with the same winners every time: nothing happens.
    for (let k = 0; k < 6; k++) {
      r = await record([13, 14, 15, 16], 0);
      assert.equal(r.fair_play_withheld, undefined); assert.equal(r.rated, true);
    }
    assert.deepEqual(await flags('win_trading'), []);
    console.log('PASS: the same friends winning 6 times in a row without throw evidence are never flagged');

    // 5. Win trading between established accounts: 1 thrown loss = nothing, 2 = watch, 3 = winners withheld + unrated.
    r = await record([17, 18, 19, 20], 0, { 1: afk });
    assert.deepEqual(r.fair_play_withheld, { [id(18)]: 'afk' });
    assert.deepEqual(await flags('win_trading'), []);
    r = await record([17, 18, 19, 20], 0, { 3: left });
    assert.deepEqual(r.fair_play_withheld, { [id(20)]: 'left' });
    let wt = await flags('win_trading');
    assert.equal(wt.length, 4); assert.ok(wt.every(f => f.severity === 1));
    r = await record([19, 20, 17, 18], 0, { 1: afk, 3: afk }); // same people, seats swapped: still the same pair
    assert.deepEqual(r.fair_play_withheld, { [id(20)]: 'afk', [id(18)]: 'afk', [id(17)]: 'win_trading', [id(19)]: 'win_trading' });
    assert.equal(r.rated, false);
    wt = await flags('win_trading');
    assert.equal(wt.length, 4); assert.ok(wt.every(f => f.severity === 2 && f.hits === 2));
    // Without throw evidence the same pair plays normally again.
    r = await record([17, 18, 19, 20], 0);
    assert.equal(r.fair_play_withheld, undefined); assert.equal(r.rated, true);
    console.log('PASS: win trading needs 3 thrown losses in 7 days; watch flag at 2; winners withheld and unrated at 3');

    // 6. The same pattern with a fresh loser account is labelled alt farming.
    await asPg(); await q("update auth.users set created_at = now() where id = any($1)", [[id(22), id(24)]]);
    for (let k = 0; k < 3; k++) r = await record([21, 22, 23, 24], 0, { 1: afk, 3: afk });
    assert.deepEqual(r.fair_play_withheld, { [id(22)]: 'afk', [id(24)]: 'afk', [id(21)]: 'win_trading', [id(23)]: 'win_trading' });
    const alt = await flags('alt_farming');
    assert.equal(alt.length, 4); assert.ok(alt.every(f => f.severity === 2));
    console.log('PASS: young loser accounts in a thrown series are flagged as alt farming');

    // 7. Malformed or absent telemetry never blocks a result and never penalises.
    r = await record([25, 26, 27, 28], 0, { 1: { ...afk, userId: id(59) } });
    assert.equal(r.recorded, true); assert.equal(r.fair_play_withheld, undefined);
    r = await record([25, 26, 27, 28], 0, { 1: { autoPlays: -4 } });
    assert.equal(r.recorded, true); assert.equal(r.fair_play_withheld, undefined);
    r = await record([25, 26, 27, 28], 0, null);
    assert.equal(r.recorded, true); assert.equal(r.fair_play_withheld, undefined);
    await asPg();
    assert.equal((await q('select count(*)::int n from dominonline_private.fair_play_match_stats where user_id=$1', [id(25)]))[0].n, 0);
    console.log('PASS: forged seat ids, negative counters and old Workers are recorded without fair-play effects');

    // 8. Duplicate result does not double telemetry.
    const dup = await record([1, 2, 3, 4], 0, { 1: afk });
    await login(0, 'service_role');
    assert.equal((await q('select public.record_online_match_result($1) r', [dup.payload]))[0].r.duplicate, true);
    await asPg();
    assert.equal((await q('select count(*)::int n from dominonline_private.fair_play_match_stats where match_id=(select match_id from dominonline_private.fair_play_matches order by recorded_at desc limit 1)'))[0].n, 4);
    console.log('PASS: duplicate finalization is a no-op');

    // 9. Repeat offenders get admin watch flags; reliability tiers and badges.
    for (let k = 0; k < 4; k++) await record([31, 32, 33, 34 + k], 1, { 0: left });   // 31 leaves 4 times (different tables)
    for (let k = 0; k < 3; k++) await record([41 + k, 35, 36, 37], 0, { 1: afk });    // 35 idles 3 times
    for (let k = 0; k < 10; k++) await record([38, 45 + (k % 3), 39, 48 + (k % 3)], 0); // 38 is a steady player
    const rq = await flags('rage_quit');
    assert.ok(rq.some(f => f.user_id === id(31)));
    assert.ok((await flags('afk_farming')).some(f => f.user_id === id(35)));
    assert.equal(await tier(31), 'normal', '4 tracked matches still count as new');
    await record([31, 52, 33, 53], 0, { 0: left });
    assert.equal(await tier(31), 'low');
    assert.equal(await tier(38), 'good');
    assert.equal(await tier(59), 'normal');
    await login(1);
    const badges = (await q('select public.get_fair_play_badges($1) r', [[id(38), id(31), id(59)]]))[0].r;
    assert.deepEqual(badges.map(b => [b.user_id, b.tier]).sort(), [[id(31), 'low'], [id(38), 'good'], [id(59), 'new']].sort());
    assert.equal(badges.find(b => b.user_id === id(59)).clean_pct, null);
    assert.equal(badges.find(b => b.user_id === id(38)).clean_pct, 100);
    await assert.rejects(q('select public.get_fair_play_badges($1)', [Array.from({ length: 9 }, (_, i) => id(i + 1))]), /invalid_users/);
    await login(31);
    const mine = (await q('select public.get_my_fair_play() r'))[0].r;
    assert.equal(mine.tier, 'low'); assert.equal(mine.left, 5); assert.equal(mine.withheld_30d, 5); assert.equal(mine.last_withheld, 'left');
    console.log('PASS: rage-quit/AFK watch flags, low/good/new tiers, badges and own record');

    // 10. Admin visibility and review; observe-only switch.
    await login(1);
    await assert.rejects(q('select public.admin_list_fair_play_flags()'), e => e.code === '42501');
    await login(60);
    const open = (await q('select public.admin_list_fair_play_flags() r'))[0].r;
    assert.ok(open.length >= 10 && open[0].severity === 2 && open[0].reliability.tier);
    const target = open.find(f => f.kind === 'rage_quit');
    assert.deepEqual((await q("select public.admin_review_fair_play_flag($1, 'dismissed', 'phone battery') r", [target.id]))[0].r, { ok: true });
    assert.equal((await q("select public.admin_review_fair_play_flag($1, 'confirmed') r", [target.id]))[0].r.error, 'flag_not_open');
    assert.equal((await q("select public.admin_list_fair_play_flags('dismissed') r"))[0].r[0].note, 'phone battery');
    assert.deepEqual((await q('select public.admin_set_fair_play_enforce(false) r'))[0].r, { ok: true, enforce: false });
    r = await record([54, 55, 56, 57], 0, { 1: afk });
    assert.equal(r.fair_play_withheld, undefined, 'observe-only mode withholds nothing');
    await asPg();
    assert.equal((await q('select afk from dominonline_private.fair_play_match_stats where user_id=$1', [id(55)]))[0].afk, true);
    await login(60); await q('select public.admin_set_fair_play_enforce(true)');
    console.log('PASS: admin list/review, non-admin denied, observe-only switch keeps stats but pays everyone');

    // 11. Privacy and grants.
    for (const role of ['anon', 'authenticated', 'service_role']) {
      await login(1, role);
      for (const t of ['fair_play_match_stats', 'fair_play_flags', 'fair_play_matches', 'fair_play_config'])
        await assert.rejects(q(`select * from dominonline_private.${t}`), e => e.code === '42501');
    }
    await login(1);
    await assert.rejects(q('select public.get_quickplay_reliability($1)', [id(1)]), e => e.code === '42501');
    await login(0, 'anon');
    await assert.rejects(q('select public.get_fair_play_badges($1)', [[id(1)]]), e => e.code === '42501');
    await login(0, 'authenticated');
    await assert.rejects(q('select public.get_my_fair_play()'), /unauthenticated/);
    console.log('PASS: private tables closed, quick play tier service-only, badges authenticated-only');

    // 12. Account deletion cascades the telemetry and flags.
    await asPg();
    await q('delete from auth.users where id=$1', [id(31)]);
    assert.equal((await q('select count(*)::int n from dominonline_private.fair_play_match_stats where user_id=$1', [id(31)]))[0].n, 0);
    assert.equal((await q('select count(*)::int n from dominonline_private.fair_play_flags where user_id=$1', [id(31)]))[0].n, 0);
    console.log('PASS: account deletion removes fair-play rows');
  } finally { await db.close(); }
}
main().catch(error => { console.error(error); process.exit(1); });
