const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { createRequire } = require('node:module');

// Usage: node supabase/tests/run-local-friend-tables.cjs Saved/GoogleSignin/pglite-deps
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
    await db.exec(`create table public.blocks(a uuid, b uuid);
      create function dominonline_private.is_blocked_between(x uuid, y uuid) returns boolean language sql stable set search_path = '' as $$
        select exists (select 1 from public.blocks k where (k.a = x and k.b = y) or (k.a = y and k.b = x)); $$;`);
    await db.exec(migration('20261206120000_friend_tables.sql'));
    const [u0, u1, u2, u3, u4, u5] = users;
    const tables = async uid => (await rpc(uid, 'public.list_friend_tables()')).tables;
    await as('postgres');
    for (const f of [u1, u2, u3, u4, u5])
      await db.query("insert into public.friendships values($1, $2, 'accepted')", [u0, f]);
    await db.query("insert into public.friendships values($1, $2, 'pending')", [u1, u2]);

    assert.deepEqual(await tables(u0), []);
    for (const bad of ['ab', 'x'.repeat(25), '123', 'Admin stolu', '<b>x</b>'])
      assert.equal((await rpc(u0, 'public.create_friend_table($1)', [bad])).error, 'table_name_invalid', bad);
    const t = (await rpc(u0, 'public.create_friend_table($1)', ['  Küncdəki   stol '])).table_id;
    assert.ok(t);
    let list = await tables(u0);
    assert.equal(list.length, 1); assert.equal(list[0].name, 'Küncdəki stol'); assert.equal(list[0].my_role, 'owner');
    assert.equal(list[0].matches, 0); assert.equal(list[0].last_played, null);
    console.log('PASS: create validates and normalizes the name');

    assert.equal((await rpc(u0, 'public.add_friend_table_member($1, $2)', [t, u1])).ok, true);
    assert.equal((await rpc(u1, 'public.add_friend_table_member($1, $2)', [t, u2])).error, 'table_not_friend', 'pending friends cannot be seated');
    assert.equal((await rpc(u2, 'public.add_friend_table_member($1, $2)', [t, u3])).error, 'table_not_found', 'outsiders cannot seat people');
    assert.equal((await rpc(u0, 'public.add_friend_table_member($1, $2)', [t, u1])).error, 'table_already_seated');
    await as('postgres'); await db.query('insert into public.blocks values($1, $2)', [u5, u0]);
    assert.equal((await rpc(u0, 'public.add_friend_table_member($1, $2)', [t, u5])).error, 'table_not_friend', 'blocked players cannot be seated');
    assert.equal((await rpc(u0, 'public.add_friend_table_member($1, $2)', [t, u2])).ok, true);
    assert.equal((await rpc(u0, 'public.add_friend_table_member($1, $2)', [t, u3])).ok, true);
    assert.equal((await rpc(u0, 'public.add_friend_table_member($1, $2)', [t, u4])).error, 'table_full');
    console.log('PASS: only accepted, unblocked friends; four seats');

    // Before the table existed nothing counts; strangers do not make a table match.
    await as('postgres');
    await db.exec(`update dominonline_private.friend_tables set created_at = created_at - interval '1 minute'`);
    await record(0, [u0, u2, u1, u3], {completedAt: Date.now()});       // u0+u1 beat u2+u3
    await record(1, [u0, u2, u1, u3], {completedAt: Date.now()});       // u2+u3 win
    await record(0, [u0, u4, u1, u5], {completedAt: Date.now()});       // u0+u1 beat two outsiders: still a table match (2 members)
    await record(0, [u2, u4, u5, u0], {completedAt: Date.now()});       // u2+u5 beat u4+u0: u0 and u2 together -> counts
    await record(1, [u4, u5, users[6], users[7]], {completedAt: Date.now()}); // no members -> ignored
    list = await tables(u1);
    const card = list[0];
    assert.equal(card.matches, 4); assert.equal(typeof card.last_played, 'number'); assert.equal(card.my_role, 'member');
    const score = Object.fromEntries(card.members.map(m => [m.name, [m.wins, m.games]]));
    assert.deepEqual(score, {'Oyunçu 01': [2, 4], 'Oyunçu 02': [2, 3], 'Oyunçu 03': [2, 3], 'Oyunçu 04': [1, 2]});
    assert.equal(card.members[0].role, 'owner'); assert.equal(card.members.find(m => m.me).user_id, u1);
    console.log('PASS: running score counts matches with two or more members since the table opened');

    assert.equal((await rpc(u1, 'public.rename_friend_table($1, $2)', [t, 'Bizim stol'])).error, 'table_owner_only');
    assert.equal((await rpc(u0, 'public.rename_friend_table($1, $2)', [t, 'Bizim stol'])).ok, true);
    assert.equal((await rpc(u1, 'public.remove_friend_table_member($1, $2)', [t, u2])).error, 'table_owner_only');
    assert.equal((await rpc(u0, 'public.remove_friend_table_member($1, $2)', [t, u3])).ok, true);
    assert.equal((await tables(u3)).length, 0);
    assert.equal((await rpc(u0, 'public.leave_friend_table($1)', [t])).ok, true);
    list = await tables(u1);
    assert.equal(list[0].name, 'Bizim stol'); assert.equal(list[0].my_role, 'owner', 'the longest-seated member takes over');
    await rpc(u1, 'public.leave_friend_table($1)', [t]); await rpc(u2, 'public.leave_friend_table($1)', [t]);
    await as('postgres');
    assert.equal((await query('select count(*)::int as n from dominonline_private.friend_tables'))[0].n, 0, 'an empty table is cleared');
    console.log('PASS: rename/remove are owner-only, ownership passes on, empty tables vanish');

    for (const n of ['Bir', 'İki', 'Üç']) assert.ok((await rpc(u0, 'public.create_friend_table($1)', [n + ' stol'])).table_id);
    assert.equal((await rpc(u0, 'public.create_friend_table($1)', ['Dörd stol'])).error, 'table_limit');
    const own = (await tables(u0))[0].id;
    for (const n of ['A1', 'B2', 'C3']) {
      const id = (await rpc(u4, 'public.create_friend_table($1)', [n + ' masa'])).table_id;
      if (n === 'A1') { await as('postgres'); await db.query("insert into public.friendships values($1,$2,'accepted')", [u4, u2]); }
    }
    await rpc(u0, 'public.add_friend_table_member($1, $2)', [own, u2]);
    assert.equal((await rpc(u0, 'public.add_friend_table_member($1, $2)', [own, u4])).error, 'table_friend_limit');
    console.log('PASS: three tables per player');

    for (const role of ['anon', 'service_role']) {
      await as(role);
      await assert.rejects(query('select public.list_friend_tables()'), e => e.code === '42501');
      await assert.rejects(query("select public.create_friend_table('x stol')"), e => e.code === '42501');
    }
    assert.equal((await rpc('', 'public.list_friend_tables()')).error, 'table_auth_required');
    console.log('PASS: authenticated players only');
  } finally { await db.close(); }
}
main().catch(error => { console.error(error); process.exit(1); });
