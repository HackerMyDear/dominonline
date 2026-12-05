const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { createRequire } = require('node:module');
// Həftəsonu Çay Kuboku: every migration on isolated WASM PostgreSQL, then a whole cup week driven by
// dominonline_private.weekly_cup_tick_at(<simulated time>). No hosted DB is touched.
// Usage: node supabase/tests/run-local-weekly-cup.cjs Saved/GoogleSignin/pglite-deps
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
  const db = new PGlite({extensions: {pgcrypto}});
  const q = async (sql, args = []) => (await db.query(sql, args)).rows;
  const id = n => `00000000-0000-4000-8000-${String(n).padStart(12, '0')}`;
  async function login(n, role = 'authenticated') {
    await db.exec('reset role');
    await db.query("select set_config('request.jwt.claim.sub', $1, false)", [n ? id(n) : '']);
    await db.exec(`set role ${role}`);
  }
  const tick = async at => { await login(0, 'service_role'); return (await q('select dominonline_private.weekly_cup_tick_at($1::timestamptz) r', [at]))[0].r; };
  const cup = async n => { await login(n); return (await q('select public.get_weekly_cup() r'))[0].r; };
  const join = async (n, t, request = crypto.randomUUID()) => { await login(n); return (await q('select public.register_for_tournament($1,$2) r', [t, request]))[0].r; };
  const leave = async (n, t) => { await login(n); return (await q('select public.withdraw_from_tournament($1) r', [t]))[0].r; };
  const sql = async (text, args = []) => { await login(0, 'postgres'); return q(text, args); };
  const row = async (text, args = []) => (await sql(text, args))[0];
  const at = (iso, seconds) => new Date(new Date(iso).getTime() + seconds * 1000).toISOString();
  const matches = t => sql('select * from public.tournament_matches where tournament_id=$1 order by round_number, match_number', [t]);
  const teamOf = async (t, n) => (await row('select team_id from public.tournament_participants where tournament_id=$1 and user_id=$2', [t, id(n)])).team_id;
  try {
    await db.exec(foundation);
    const dir = path.join(__dirname, '..', 'migrations');
    for (const file of fs.readdirSync(dir).filter(f => f.endsWith('.sql')).sort()) {
      try { await db.exec(fs.readFileSync(path.join(dir, file), 'utf8')); }
      catch (error) { throw new Error(`${file}: ${error.message}`); }
    }
    for (let n = 1; n <= 12; n++) {
      await q('insert into auth.users(id,email,raw_user_meta_data,is_anonymous) values($1,$2,$3,$4)',
        [id(n), `cup${n}@example.invalid`, {username: `cup${n}`, display_name: `Cup ${n}`}, n === 12]);
    }
    // Levels 7,6,...,1 for players 1..7 so the strongest-with-newest pairing is visible.
    for (let n = 1; n <= 7; n++) await sql('update public.profiles set level=$2, coins=500 where id=$1', [id(n), 8 - n]);

    // 1. The tick creates exactly one open, free, visible cup for the coming Saturday 20:00 Baku.
    const now = (await row('select clock_timestamp() t')).t.toISOString();
    const first = await tick(now);
    assert.deepEqual(first.failures, []);
    assert.ok(first.open_cup);
    assert.equal((await tick(now)).open_cup, first.open_cup, 'second tick reuses the cup');
    const t1 = first.open_cup;
    const cfg = await row(`select status, team_mode, entry_coin_cost::int fee, operations_enabled, is_visible,
      extract(dow from start_at at time zone 'Asia/Baku')::int dow, to_char(start_at at time zone 'Asia/Baku','HH24:MI') hm,
      start_at - registration_end gap, (select count(*)::int from public.tournament_reward_definitions where tournament_id=t.id) rewards
      from public.tournaments t where id=$1`, [t1]);
    assert.deepEqual({...cfg, gap: undefined}, {status: 'registration_open', team_mode: 'team_2v2', fee: 0, operations_enabled: true,
      is_visible: true, dow: 6, hm: '20:00', gap: undefined, rewards: 3});
    assert.equal((await row("select count(*)::int n from public.tournaments where metadata->>'weekly_cup'='true'")).n, 1);
    let view = await cup(2);
    assert.equal(view.next.tournament_id, t1);
    assert.equal(view.next.my_state, 'none');
    assert.equal(view.current, null);
    await login(2);
    assert.equal((await q('select public.get_tournaments(0,false) r'))[0].r.weekly_cup.next.tournament_id, t1, 'list carries the cup card');
    console.log('PASS: weekly cup auto-created once (Saturday 20:00 Baku, free, 2x2, cosmetic rewards) and listed');

    // 2. Solo join through the existing RPC, idempotent retry, leave + rejoin, guests refused, no coins spent.
    const r2 = crypto.randomUUID();
    const receipt = await join(2, t1, r2);
    assert.equal(receipt.fee_paid, 0);
    assert.equal(receipt.duplicate, false);
    assert.equal((await join(2, t1, r2)).duplicate, true);
    await assert.rejects(join(2, t1), /tournament_already_registered/);
    for (const n of [1, 3, 4, 5, 6, 7]) assert.equal((await join(n, t1)).duplicate, false);
    assert.equal((await leave(1, t1)).withdrawn, true);
    assert.equal((await cup(1)).next.my_state, 'none');
    await join(1, t1); // rejoins last: the odd player at close
    await assert.rejects(join(12, t1), /tournament_auth_required/);
    assert.equal((await cup(1)).next.my_state, 'registered_solo');
    assert.equal((await cup(1)).next.participant_count, 7);
    assert.equal(Number((await row('select coins from public.profiles where id=$1', [id(1)])).coins), 500);
    console.log('PASS: free solo join via register_for_tournament, duplicate-safe, leave/rejoin, guest refused');

    // 3. Close: 7 solos -> 3 teams strongest-with-newest, the last sign-up is wait-listed into next week.
    const end1 = (await row('select registration_end e, start_at s from public.tournaments where id=$1', [t1]));
    const closeAt = at(end1.e.toISOString(), 1), startAt = end1.s.toISOString();
    const closed = await tick(closeAt);
    assert.deepEqual(closed.failures, []);
    assert.equal(closed.closed[0].result, 'bracket');
    assert.equal(closed.closed[0].teams, 3);
    const tour1 = await row('select status, bracket_size, bracket_entrants from public.tournaments where id=$1', [t1]);
    assert.deepEqual(tour1, {status: 'registration_closed', bracket_size: 4, bracket_entrants: 3});
    // Levels: p2=6, p3=5, p4=4, p5=3, p6=2, p7=1, p1 (7) is wait-listed -> pairs (2,7), (3,6), (4,5).
    assert.equal(await teamOf(t1, 2), await teamOf(t1, 7));
    assert.equal(await teamOf(t1, 3), await teamOf(t1, 6));
    assert.equal(await teamOf(t1, 4), await teamOf(t1, 5));
    assert.equal(await teamOf(t1, 1), null);
    view = await cup(1);
    assert.equal(view.current.my_state, 'waitlisted');
    const t2 = view.next.tournament_id;
    assert.notEqual(t2, t1);
    assert.equal(view.next.my_state, 'carried_over');
    assert.ok(new Date(view.next.start_at) - new Date(startAt) === 7 * 864e5, 'carried to the following Saturday');
    assert.ok((await cup(2)).current.my_team_name, 'team gets a tea name');
    let ms = await matches(t1);
    assert.equal(ms.filter(m => m.is_bye).length, 1);
    const r1 = ms.find(m => m.round_number === 1 && !m.is_bye);
    assert.equal(r1.status, 'ready');
    assert.equal(r1.scheduled_at.toISOString(), startAt, 'round 1 is called for the start time');
    assert.equal(r1.schedule_revision, 1);
    console.log('PASS: close pairs solos, shrinks to a 3-team bracket with a bye, wait-lists and carries the odd player');

    // 4. Start.
    const started = await tick(at(startAt, 1));
    assert.equal(started.started, 1);
    assert.equal((await row('select status from public.tournaments where id=$1', [t1])).status, 'in_progress');
    assert.equal((await cup(2)).current.my_state, 'active');
    assert.equal((await row("select count(*)::int n from public.tournament_participants where tournament_id=$1 and registration_status='active'", [t1])).n, 6);

    // 5. No-show: only team A marks ready -> team A goes through, the final is called.
    const teamA = r1.team_a_id, teamB = r1.team_b_id;
    await sql(`insert into public.tournament_match_readiness(match_id,user_id,schedule_revision)
      select $1, user_id, 1 from public.tournament_participants where tournament_id=$2 and team_id=$3`, [r1.id, t1, teamA]);
    const ff = await tick(at(r1.grace_deadline_at.toISOString(), 1));
    assert.deepEqual(ff.failures, []);
    assert.equal(ff.forfeits, 1);
    ms = await matches(t1);
    const done = ms.find(m => m.id === r1.id);
    assert.equal(done.status, 'forfeit');
    assert.equal(done.winner_team_id, teamA);
    const lost = await sql('select rank, placement_from, registration_status from public.tournament_participants where team_id=$1', [teamB]);
    assert.deepEqual(lost.map(p => [p.rank, p.placement_from, p.registration_status]), [[3, 3, 'eliminated'], [3, 3, 'eliminated']]);
    const final = ms.find(m => m.round_number === 2);
    assert.equal(final.status, 'ready');
    assert.ok(final.scheduled_at, 'final is scheduled automatically');
    console.log('PASS: start, unattended no-show forfeit to the side that was ready, final auto-scheduled');

    // 6. Final with nobody ready: one second call, then team A goes through; cup completes and prizes arrive.
    // The existing finalizer stamps end_at with the real clock; move this simulated cup into the past first.
    await sql(`update public.tournaments set registration_start=now()-interval '3 days', registration_end=now()-interval '2 hours',
      start_at=now()-interval '1 hour' where id=$1`, [t1]);
    const tie = await tick(at(final.grace_deadline_at.toISOString(), 1));
    assert.equal(tie.forfeits, 0);
    const again = (await matches(t1)).find(m => m.round_number === 2);
    assert.equal(again.schedule_revision, 2, 'second call');
    assert.equal(again.status, 'ready');
    const fin = await tick(at(again.grace_deadline_at.toISOString(), 1));
    assert.deepEqual(fin.failures, []);
    assert.equal(fin.forfeits, 1);
    const t1done = await row('select status, champion_team_id, reward_distribution_status from public.tournaments where id=$1', [t1]);
    assert.equal(t1done.status, 'completed');
    assert.equal(t1done.champion_team_id, again.team_a_id);
    assert.equal(t1done.reward_distribution_status, 'completed');
    const champs = (await sql('select user_id from public.tournament_participants where team_id=$1', [again.team_a_id])).map(r => r.user_id);
    const items = await sql(`select i.item_key from public.player_inventory v join public.cosmetic_items i on i.id=v.item_id
      where v.user_id=$1 and i.metadata->>'weekly_cup'='true' order by 1`, [champs[0]]);
    assert.deepEqual(items.map(r => r.item_key), ['badge_cay_kuboku_istirakcisi', 'drink_qizil_armudu', 'title_cay_kuboku_cempionu']);
    const finalists = (await sql('select user_id from public.tournament_participants where team_id=$1', [again.team_b_id])).map(r => r.user_id);
    const fItems = await sql(`select i.item_key from public.player_inventory v join public.cosmetic_items i on i.id=v.item_id
      where v.user_id=$1 and i.metadata->>'weekly_cup'='true' order by 1`, [finalists[0]]);
    assert.deepEqual(fItems.map(r => r.item_key), ['badge_cay_kuboku_finalcisi', 'badge_cay_kuboku_istirakcisi']);
    assert.equal(Number((await row("select coalesce(sum(amount),0) s from public.coin_transactions where reference_id like 'tour:%'")).s), 0, 'no coins in prizes');
    const champN = Number(champs[0].slice(-2));
    const cv = await cup(champN);
    assert.equal(cv.last.my_state, 'champion');
    assert.equal(cv.last.champion_names.length, 2);
    assert.equal(cv.current, null);
    console.log('PASS: tie gets a second call, then the cup finishes itself; title + gold armudu + badges, XP, no coins');

    // 7. Too few next week: carried player + one new player -> cancelled kindly, both carried again.
    await join(8, t2);
    const end2 = await row('select registration_end e from public.tournaments where id=$1', [t2]);
    const low = await tick(at(end2.e.toISOString(), 1));
    assert.deepEqual(low.failures, []);
    assert.equal(low.closed[0].result, 'carried_over');
    assert.equal(low.closed[0].carried, 2);
    view = await cup(8);
    assert.equal(view.last.status, 'cancelled');
    assert.equal(view.last.cancel_reason, 'not_enough_players');
    assert.equal(view.last.my_state, 'carried_over');
    assert.equal(view.next.my_state, 'carried_over');
    const t3 = view.next.tournament_id;
    assert.equal((await cup(1)).next.tournament_id, t3);
    console.log('PASS: fewer than 4 players -> cancelled with a friendly reason and everyone carried to next week');

    // 8. Reminder push to regulars who have not joined yet, once; tick is service-only.
    await sql("insert into public.push_devices(token,user_id,platform) values($1,$2,'android')", ['tok-weekly-cup-'.padEnd(40, 'x'), id(2)]);
    const end3 = await row('select registration_end e from public.tournaments where id=$1', [t3]);
    const push = await tick(at(end3.e.toISOString(), -60));
    assert.deepEqual(push.failures, []);
    assert.equal(push.pushes, 1);
    assert.equal((await tick(at(end3.e.toISOString(), -30))).pushes, 0, 'deduped');
    assert.equal((await row("select count(*)::int n from dominonline_private.push_outbox where user_id=$1 and data->>'weekly_cup'='true'", [id(2)])).n, 1);
    await login(3);
    await assert.rejects(q('select public.weekly_cup_tick()'), /permission denied|tournament_server_denied/);
    await assert.rejects(q('select dominonline_private.weekly_cup_tick_at(now())'), /permission denied|tournament_server_denied/);
    await login(0, 'anon');
    await assert.rejects(q('select public.get_weekly_cup()'), /permission denied/);
    console.log('PASS: one reminder push to regulars (deduped); tick is service-role only; guests cannot read');

    // 9. Disabled config stops new cups.
    await sql('update dominonline_private.weekly_cup_config set enabled=false');
    assert.equal((await tick(at(end3.e.toISOString(), 86400 * 14))).enabled, false);
    console.log('PASS: config switch pauses the cup');
  } finally {
    await db.close();
  }
}

main().catch(error => { console.error(error); process.exitCode = 1; });
