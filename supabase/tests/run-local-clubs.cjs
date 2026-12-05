const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { createRequire } = require('node:module');

// Usage: node supabase/tests/run-local-clubs.cjs Saved/GoogleSignin/pglite-deps
async function main() {
  if (!process.argv[2]) throw new Error('Pass the PGlite dependency directory.');
  const { PGlite } = createRequire(path.join(path.resolve(process.argv[2]), 'package.json'))('@electric-sql/pglite');
  const db = new PGlite();
  const users = Array.from({length: 40}, (_, i) => `00000000-0000-4000-8000-${String(i + 1).padStart(12, '0')}`);
  const migration = name => fs.readFileSync(path.join(__dirname, '..', 'migrations', name), 'utf8');
  let matchCounter = 0;
  async function as(role, uid = '') {
    await db.exec('reset role');
    await db.query("select set_config('request.jwt.claim.sub', $1, false)", [uid]);
    await db.exec(`set role ${role}`);
  }
  const query = async (sql, args = []) => (await db.query(sql, args)).rows;
  const rpc = async (uid, sql, args = []) => { await as('authenticated', uid); return (await query(`select ${sql} as r`, args))[0].r; };
  async function record(winner, seats, extra = {}) {
    const id = (++matchCounter).toString(16).padStart(32, '0');
    await as('service_role');
    return (await query('select public.record_online_match_result($1) as r', [{
      schema: 1, matchId: id, finalizationId: `${id}:final:v1`, winner, completedAt: 1762200000000,
      players: seats.map((userId, seat) => ({userId, seat, team: seat % 2})), ...extra,
    }]))[0].r;
  }
  async function events() {
    await as('postgres');
    return query('select user_id, points, won from dominonline_private.club_point_events order by created_at, user_id');
  }
  async function setClock(sql) {
    await as('postgres');
    await db.exec(`create or replace function dominonline_private.club_now() returns timestamptz
      language sql stable set search_path = '' as $$ select ${sql}; $$;`);
  }
  try {
    await db.exec(`
      create role anon; create role authenticated; create role service_role bypassrls;
      create schema auth; create schema dominonline_private;
      create table auth.users(id uuid primary key);
      create table public.profiles(id uuid primary key references auth.users(id) on delete cascade, username text, display_name text);
      create table public.user_roles(user_id uuid, role text);
      create table public.friendships(requester uuid, addressee uuid, status text);
      create function auth.uid() returns uuid language sql stable set search_path = '' as $$
        select nullif(current_setting('request.jwt.claim.sub', true), '')::uuid; $$;
      create function dominonline_private.social_caller() returns uuid language sql stable security definer set search_path = '' as $$
        select p.id from public.profiles p where p.id = auth.uid(); $$;
      create function dominonline_private.register_match_reward(uuid, uuid, text, text)
        returns uuid language sql as $$ select gen_random_uuid(); $$;
      create function dominonline_private.is_user_anonymous(uuid) returns boolean language sql as $$ select false; $$;
      create function dominonline_private.baku_today() returns date language sql as $$ select current_date; $$;
      create function dominonline_private.daily_paid_matches(uuid, timestamptz) returns integer language sql as $$ select 0; $$;
      create table dominonline_private.fvb_match_players(match_id uuid, user_id uuid, seat integer, won boolean, paid boolean, reward_event_id uuid);
      grant usage on schema auth, public, dominonline_private to anon, authenticated, service_role;
      grant execute on function auth.uid() to anon, authenticated, service_role;
    `);
    for (const id of users) {
      await db.query('insert into auth.users values($1)', [id]);
      await db.query('insert into public.profiles values($1,$2,$3)', [id, `u${id.slice(-2)}`, `Oyunçu ${id.slice(-2)}`]);
    }
    await db.exec(migration('20261104170000_online_results_rating.sql'));
    await db.exec(`alter table dominonline_private.online_match_results
      add column bot_seats integer[] not null default '{}', add column rated boolean not null default true,
      add column rewarded boolean not null default true, add column mode text not null default 'online';`);
    await db.exec(migration('20261123120000_online_result_m2.sql'));
    await db.exec(migration('20261201100000_friend_rivalry.sql'));
    await db.exec(migration('20261202100000_neighbourhood_clubs.sql'));
    const [u0, u1, u2, u3, u4, u5] = users;

    // --- Creating clubs ---
    const home0 = await rpc(u0, 'public.get_club_home()');
    assert.equal(home0.club, null); assert.deepEqual(home0.goals, [25, 75, 150]); assert.equal(home0.cooldown_until, null);
    for (const bad of ['ab', 'x'.repeat(25), '123', 'Admin Klub', 'Bad<script>', ' '])
      assert.equal((await rpc(u0, 'public.create_club($1, $2)', [bad, 'baku'])).error, 'club_name_invalid', bad);
    assert.equal((await rpc(u0, 'public.create_club($1, $2)', ['Yasamal Ustaları', 'paris'])).error, 'club_invalid');
    assert.equal((await rpc(u0, 'public.create_club($1, $2, 9)', ['Yasamal Ustaları', 'baku'])).error, 'club_invalid');
    const a = (await rpc(u0, 'public.create_club($1, $2, 3, 2, 1)', ['  Yasamal   Ustaları ', 'baku'])).club_id;
    assert.ok(a);
    assert.equal((await rpc(u0, 'public.create_club($1, $2)', ['İkinci Klub', 'baku'])).error, 'club_already_member');
    assert.equal((await rpc(u2, 'public.create_club($1, $2)', ['yasamal ustaları', 'ganja'])).error, 'club_name_taken');
    const b = (await rpc(u2, 'public.create_club($1, $2)', ["Gəncə Nar'ı", 'ganja'])).club_id;
    assert.ok(b);
    const home = await rpc(u0, 'public.get_club_home()');
    assert.equal(home.club.name, 'Yasamal Ustaları'); assert.equal(home.club.city, 'baku');
    assert.equal(home.club.emblem, 3); assert.equal(home.club.color, 2); assert.equal(home.club.motto, 1);
    assert.equal(home.club.my_role, 'owner'); assert.equal(home.club.members.length, 1); assert.equal(home.club.week_points, 0);
    console.log('PASS: create club validates name/city/style, normalizes spaces, enforces unique names and one club per player');

    // --- Joining ---
    assert.equal((await rpc(u1, 'public.join_club($1)', ['00000000-0000-4000-8000-ffffffffffff'])).error, 'club_not_found');
    assert.equal((await rpc(u1, 'public.join_club($1)', [a])).club_id, a);
    assert.equal((await rpc(u1, 'public.join_club($1)', [b])).error, 'club_already_member');
    console.log('PASS: join and single membership');

    // --- Scoring ---
    // Seats: 0=u0(A) 1=u2(B) 2=u1(A) 3=u3(no club). Team 0 = u0+u1 (club partners), team 1 = u2+u3.
    assert.equal((await record(0, [u0, u2, u1, u3])).recorded, true);
    let ev = await events();
    const pts = Object.fromEntries(ev.map(e => [e.user_id, e.points]));
    assert.deepEqual(pts, {[u0]: 5, [u1]: 5, [u2]: 1}, 'win 1+2, partner +1, derby +1; loser finish 1; no club no row');
    // Loss for club A: u0+u1 lose to u2+u3 -> 1 + partner 1 = 2 each; u2 wins vs other club -> 1+2+1 = 4.
    await record(1, [u0, u2, u1, u3]);
    ev = await events();
    assert.deepEqual(ev.slice(3).map(e => [e.user_id, e.points]).sort(), [[u0, 2], [u1, 2], [u2, 4]].sort());
    console.log('PASS: finish/win/partner/derby points');
    const before = (await events()).length;
    await record(0, [u0, u1, u3, u4]); // u0 vs u1: same club on opposite teams
    assert.equal((await events()).length, before, 'club-mates on opposite teams earn nothing');
    await record(0, [u0, 'bot', u1, 'bot'], {mode: 'friends_vs_bots', bot_seats: [1, 3]});
    assert.equal((await events()).length, before, 'friends-vs-bots earns nothing');
    await record(0, [u0, 'bot', u3, 'bot'], {bot_seats: [1, 3]});
    assert.equal((await events()).length, before, 'humans on one side only earns nothing');
    console.log('PASS: no points for club-vs-itself, friends-vs-bots or bot-only opponents');
    await as('postgres');
    await db.query(`insert into dominonline_private.club_point_events(match_id, user_id, club_id, week_start, points, won)
      select gen_random_uuid(), $1, $2, dominonline_private.club_week_start(now()), 1, false from generate_series(1, 18)`, [u2, b]);
    await record(0, [u2, u3, u4, u5]);
    assert.equal((await events()).filter(e => e.user_id === u2).length, 20, 'daily cap of 20 scored matches');
    console.log('PASS: daily cap');

    const homeA = await rpc(u1, 'public.get_club_home()');
    assert.equal(homeA.club.week_points, 14); assert.equal(homeA.club.week_matches, 4);
    assert.equal(homeA.club.active_members, 2); assert.equal(homeA.club.rank, 2); assert.equal(homeA.club.city_rank, 1);
    assert.equal(homeA.club.my_role, 'member'); assert.equal(homeA.club.members.find(m => m.me).user_id, u1);
    assert.equal(homeA.club.members[0].week_points, 7);
    const list = (await rpc(u5, 'public.list_clubs()')).clubs;
    assert.deepEqual(list.map(c => [c.name, c.rank]), [["Gəncə Nar'ı", 1], ['Yasamal Ustaları', 2]]);
    assert.deepEqual((await rpc(u5, 'public.list_clubs($1)', ['baku'])).clubs.map(c => c.id), [a]);
    assert.deepEqual((await rpc(u5, 'public.list_clubs($1, $2)', [null, 'NAR'])).clubs.map(c => c.id), [b]);
    assert.equal((await rpc(u5, 'public.list_clubs($1, $2)', [null, 'x'.repeat(30)])).error, 'club_name_invalid');
    console.log('PASS: home card (points, matches, ranks, members) and list (rank, city, search)');

    // --- Leaving, cooldown, kicks, ownership ---
    assert.equal((await rpc(u3, 'public.join_club($1)', [a])).club_id, a);
    assert.equal((await rpc(u1, 'public.kick_club_member($1)', [u3])).error, 'club_owner_required');
    assert.equal((await rpc(u0, 'public.kick_club_member($1)', [u0])).error, 'club_invalid');
    assert.equal((await rpc(u0, 'public.kick_club_member($1)', [u3])).kicked, true);
    assert.equal((await rpc(u3, 'public.join_club($1)', [a])).error, 'club_kicked');
    assert.equal((await rpc(u3, 'public.join_club($1)', [b])).club_id, b, 'a kick only bars that club');
    assert.equal((await rpc(u3, 'public.leave_club()')).left, true);
    assert.ok((await rpc(u3, 'public.get_club_home()')).cooldown_until > Date.now());
    assert.equal((await rpc(u3, 'public.join_club($1)', [b])).error, 'club_cooldown');
    assert.equal((await rpc(u3, 'public.create_club($1, $2)', ['Hoppers', 'quba'])).error, 'club_cooldown');
    assert.equal((await rpc(u3, 'public.leave_club()')).error, 'club_not_member');
    assert.equal((await rpc(u0, 'public.leave_club()')).left, true);
    const heir = await rpc(u1, 'public.get_club_home()');
    assert.equal(heir.club.my_role, 'owner', 'ownership passes to the longest-serving member');
    assert.equal(heir.club.week_points, 14, 'points earned stay with the club after a member leaves');
    console.log('PASS: kick, leave cooldown, ownership transfer, points stay');

    // --- Capacity ---
    const big = (await rpc(users[10], 'public.create_club($1, $2)', ['Sumqayıt Otuz', 'sumgait'])).club_id;
    for (let i = 11; i < 40; ++i) assert.equal((await rpc(users[i], 'public.join_club($1)', [big])).club_id, big);
    assert.equal((await rpc(u4, 'public.join_club($1)', [big])).error, 'club_full');
    console.log('PASS: 30-member cap');

    // --- Weekly finalization ---
    await as('postgres');
    await db.query(`insert into dominonline_private.club_point_events(match_id, user_id, club_id, week_start, points, won)
      select gen_random_uuid(), $1, $2, dominonline_private.club_week_start(now()), 5, true from generate_series(1, 30)`, [users[11], big]);
    await db.query(`insert into dominonline_private.club_point_events(match_id, user_id, club_id, week_start, points, won)
      select gen_random_uuid(), u, $1, dominonline_private.club_week_start(now()), 1, false
      from unnest($2::uuid[]) u`, [big, users.slice(12, 16)]);
    await setClock("pg_catalog.now() + interval '7 days'");
    const next = await rpc(u1, 'public.get_club_home()');
    assert.equal(next.club.week_points, 0, 'new week starts at zero');
    assert.equal(next.club.last_week.points, 14);
    assert.deepEqual(next.club.last_week.trophies, ['bronze', 'city', 'mvp']);
    await as('postgres');
    const trophies = await query(`select c.name, t.kind, t.points from dominonline_private.club_trophies t
      join dominonline_private.clubs c on c.id = t.club_id order by c.name, t.kind`);
    assert.deepEqual(trophies.map(t => `${t.name}:${t.kind}`), [
      "Gəncə Nar'ı:city", "Gəncə Nar'ı:mvp", "Gəncə Nar'ı:silver",
      'Sumqayıt Otuz:city', 'Sumqayıt Otuz:full_table', 'Sumqayıt Otuz:gold', 'Sumqayıt Otuz:mvp', 'Sumqayıt Otuz:samovar_3',
      'Yasamal Ustaları:bronze', 'Yasamal Ustaları:city', 'Yasamal Ustaları:mvp',
    ]);
    await rpc(u1, 'public.get_club_home()'); await rpc(u5, 'public.list_clubs()');
    await as('postgres');
    assert.equal((await query('select count(*)::int as n from dominonline_private.club_trophies'))[0].n, 11, 'finalize is idempotent');
    const card = (await rpc(u5, 'public.list_clubs($1)', ['sumgait'])).clubs[0];
    assert.deepEqual(card.trophies, {gold: 1, silver: 0, bronze: 0, city: 1, samovar: 1, full_table: 1});
    console.log('PASS: weekly podium, city champion, samovar goals, full table, MVP; idempotent');

    // --- Dissolve and account deletion ---
    assert.equal((await rpc(u2, 'public.leave_club()')).left, true);
    await as('postgres');
    assert.equal((await query('select count(*)::int as n from dominonline_private.clubs where id=$1', [b]))[0].n, 0,
      'last member leaving dissolves the club');
    await db.query('delete from auth.users where id=$1', [users[10]]);
    assert.equal((await query("select user_id from dominonline_private.club_members where club_id=$1 and role='owner'", [big]))[0].user_id,
      users[11], 'deleted owner hands over');
    console.log('PASS: dissolve on empty, account deletion transfers ownership');

    // --- Admin removal ---
    assert.equal((await rpc(u5, 'public.admin_remove_club($1)', [big])).error, 'club_admin_required');
    await as('postgres'); await db.query("insert into public.user_roles values($1,'admin')", [u5]);
    assert.equal((await rpc(u5, 'public.admin_remove_club($1)', [big])).removed, true);
    await as('postgres');
    assert.equal((await query('select count(*)::int as n from dominonline_private.club_members where club_id=$1', [big]))[0].n, 0);
    console.log('PASS: admin removal');

    // --- Security ---
    await as('authenticated');
    assert.equal((await query('select public.get_club_home() as r'))[0].r.error, 'club_auth_required');
    for (const role of ['anon', 'service_role']) {
      await as(role, u1);
      await assert.rejects(query('select public.get_club_home()'), e => e.code === '42501');
      await assert.rejects(query("select public.create_club('Xx Yy', 'baku')"), e => e.code === '42501');
    }
    for (const role of ['anon', 'authenticated', 'service_role']) {
      await as(role, u1);
      for (const t of ['clubs', 'club_members', 'club_point_events', 'club_trophies'])
        await assert.rejects(query(`select * from dominonline_private.${t}`), e => e.code === '42501');
      await assert.rejects(query('select dominonline_private.finalize_club_weeks()'), e => e.code === '42501');
    }
    console.log('PASS: authenticated-only RPCs, private tables and helpers inaccessible');

    // A broken club scorer must never block a result.
    await as('postgres');
    await db.exec(`create or replace function dominonline_private.club_week_start(p_at timestamptz) returns date
      language sql immutable set search_path = '' as $$ select 1/0 + current_date; $$;`);
    const safe = await record(0, [u1, u4, users[20], u5]);
    assert.equal(safe.recorded, true);
    console.log('PASS: scoring failure does not block result recording');
  } finally { await db.close(); }
}
main().catch(error => { console.error(error); process.exit(1); });
