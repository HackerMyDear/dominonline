const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { createRequire } = require('node:module');

// Usage: node supabase/tests/run-local-club-memories.cjs Saved/GoogleSignin/pglite-deps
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
    await db.exec(migration('20261206110000_club_memories.sql'));
    const [u0, u1, u2, u3, u4] = users;
    const mem = uid => rpc(uid, 'public.get_club_memories()');

    assert.deepEqual(await mem(u0), {club: null}, 'no club, no memories');
    const a = (await rpc(u0, 'public.create_club($1, $2)', ['Yasamal Ustaları', 'baku'])).club_id;
    const b = (await rpc(u2, 'public.create_club($1, $2)', ['Gəncə Narı', 'ganja'])).club_id;
    await rpc(u1, 'public.join_club($1)', [a]);
    await rpc(u3, 'public.join_club($1)', [b]);
    let m = await mem(u0);
    assert.deepEqual(m.club, {id: a, name: 'Yasamal Ustaları'});
    assert.deepEqual(m.totals, {matches: 0, wins: 0});
    assert.equal(m.plaque, null); assert.deepEqual(m.frames, []); assert.deepEqual(m.trophies, []);
    console.log('PASS: empty club has an empty wall');

    // Seats alternate teams: [u0, u2, u1, u3] puts u0+u1 (club A) against u2+u3 (club B).
    await record(0, [u0, u2, u1, u3]);            // A wins with a club-mate and beats club B: memorable
    await record(1, [u0, u2, u1, u3]);            // B wins: memorable for B, a loss for A
    await record(0, [u0, u2, u4, u3]);            // u0 wins with a stranger against B: 1+2+1 = 4, memorable
    m = await mem(u1);
    assert.deepEqual(m.totals, {matches: 3, wins: 2});
    assert.deepEqual(m.plaque, {user_id: u0, name: 'Oyunçu 01', games: 3});
    assert.equal(m.frames.length, 2);
    assert.deepEqual(m.frames.map(f => [f.winners, f.opponents]), [
      [['Oyunçu 01'], ['Oyunçu 03', 'Oyunçu 04']],
      [['Oyunçu 01', 'Oyunçu 02'], ['Oyunçu 03', 'Oyunçu 04']],
    ]);
    assert.equal(typeof m.frames[0].at, 'number');
    const mb = await mem(u3);
    assert.equal(mb.club.id, b); assert.equal(mb.frames.length, 1);
    assert.deepEqual(mb.frames[0].winners, ['Oyunçu 03', 'Oyunçu 04']);
    console.log('PASS: totals, plaque for the most frequent member, framed memorable wins newest first, per club');

    await as('postgres');
    for (let w = 0; w < 10; ++w)
      await db.query(`insert into dominonline_private.club_trophies(club_id, week_start, kind, user_id, points)
        values($1, date '2026-09-07' + $2 * 7, $3, $4, $5)`, [a, w, w % 2 ? 'mvp' : 'samovar_1', w % 2 ? u1 : null, 30 + w]);
    m = await mem(u0);
    assert.equal(m.trophies.length, 8, 'the wall shows the newest eight');
    assert.deepEqual(m.trophies[0], {kind: 'mvp', week_start: '2026-11-09', name: 'Oyunçu 02', points: 39});
    assert.equal(m.trophies[1].name, null);
    console.log('PASS: trophy wall newest first with the MVP name');

    // The plaque follows current members: when u0 leaves, u1 holds it.
    await rpc(u0, 'public.leave_club()');
    m = await mem(u1);
    assert.equal(m.plaque.user_id, u1); assert.equal(m.plaque.games, 2);
    assert.deepEqual(await mem(u0), {club: null});
    console.log('PASS: a former member loses the plaque');

    for (const role of ['anon', 'service_role']) {
      await as(role);
      await assert.rejects(query('select public.get_club_memories()'), e => e.code === '42501');
    }
    assert.equal((await rpc('', 'public.get_club_memories()')).error, 'club_auth_required');
    console.log('PASS: authenticated players only');
  } finally { await db.close(); }
}
main().catch(error => { console.error(error); process.exit(1); });
