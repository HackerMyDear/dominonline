const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { createRequire } = require('node:module');

// Usage: node supabase/tests/run-local-friend-rivalry.cjs Saved/GoogleSignin/pglite-deps
async function main() {
  if (!process.argv[2]) throw new Error('Pass the PGlite dependency directory.');
  const { PGlite } = createRequire(path.join(path.resolve(process.argv[2]), 'package.json'))('@electric-sql/pglite');
  const db = new PGlite();
  const users = Array.from({length: 6}, (_, i) => `00000000-0000-4000-8000-00000000000${i + 1}`);
  const migration = name => fs.readFileSync(path.join(__dirname, '..', 'migrations', name), 'utf8');
  async function as(role, uid = '') {
    await db.exec('reset role');
    await db.query("select set_config('request.jwt.claim.sub', $1, false)", [uid]);
    await db.exec(`set role ${role}`);
  }
  const query = async (sql, args = []) => (await db.query(sql, args)).rows;
  async function record(id, winner, seats = users.slice(0, 4), extra = {}) {
    await as('service_role');
    return (await query('select public.record_online_match_result($1) as r', [{
      schema: 1, matchId: id.repeat(32), finalizationId: `${id.repeat(32)}:final:v1`,
      winner, completedAt: 1762200000000,
      players: seats.map((userId, seat) => ({userId, seat, team: seat % 2})), ...extra,
    }]))[0].r;
  }
  async function rivalries(uid = users[0]) {
    await as('authenticated', uid);
    return (await query('select public.get_friend_rivalries() as r'))[0].r;
  }
  try {
    await db.exec(`
      create role anon; create role authenticated; create role service_role bypassrls;
      create schema auth; create schema dominonline_private;
      create table auth.users(id uuid primary key);
      create table public.profiles(id uuid primary key, username text, display_name text);
      create table public.user_roles(user_id uuid, role text);
      create table public.friendships(requester uuid, addressee uuid, status text);
      create function auth.uid() returns uuid language sql stable set search_path = '' as $$
        select nullif(current_setting('request.jwt.claim.sub', true), '')::uuid; $$;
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
      await db.query('insert into public.profiles values($1,$2,$2)', [id, id]);
    }
    await db.exec(migration('20261104170000_online_results_rating.sql'));
    await db.exec(`alter table dominonline_private.online_match_results
      add column bot_seats integer[] not null default '{}', add column rated boolean not null default true,
      add column rewarded boolean not null default true, add column mode text not null default 'online';`);
    await db.exec(migration('20261123120000_online_result_m2.sql'));
    const feature = path.join(__dirname, '..', 'migrations', '20261201100000_friend_rivalry.sql');
    if (fs.existsSync(feature)) await db.exec(fs.readFileSync(feature, 'utf8'));
    assert.equal((await query("select to_regprocedure('public.get_friend_rivalries()') is not null as present"))[0].present, true,
      'friend rivalry RPC must exist');
    await db.query("insert into public.friendships values($1,$2,'accepted'),($3,$1,'accepted'),($1,$4,'pending'),($1,$5,'accepted')",
      [users[0], users[1], users[2], users[3], users[4]]);
    assert.deepEqual(await rivalries(), []);
    assert.equal((await record('a', 0)).recorded, true);
    assert.equal((await record('b', 0)).recorded, true);
    assert.equal((await record('c', 1)).recorded, true);
    assert.equal((await record('d', 0, [users[0], users[2], users[1], users[3]])).recorded, true);
    assert.deepEqual(await rivalries(), [
      {friend_id: users[1], my_wins: 2, their_wins: 1, together_games: 1, together_wins: 1},
      {friend_id: users[2], my_wins: 1, their_wins: 0, together_games: 3, together_wins: 2},
    ]);
    console.log('PASS: opponent wins, partner wins/losses, reversed friendship, pending/non-friends and unplayed friends');
    const rating = (await query('select public.get_my_rating() as r'))[0].r;
    assert.equal(rating.matches, 4); assert.equal(rating.wins, 3);
    assert.equal((await record('a', 99, [], {finalizationId: 'broken'})).duplicate, true);
    assert.equal((await rivalries())[0].my_wins, 2);
    await as('postgres');
    assert.equal((await query('select count(*)::int as n from dominonline_private.online_match_participants'))[0].n, 16);
    console.log('PASS: malformed duplicate exits early and does not double-count participants');
    assert.deepEqual(await rivalries(users[1]), [{friend_id: users[0], my_wins: 1, their_wins: 2, together_games: 1, together_wins: 1}]);
    console.log('PASS: caller-relative counts do not leak other relationships');
    for (const role of ['anon', 'service_role']) {
      await as(role);
      await assert.rejects(query('select public.get_friend_rivalries()'), e => e.code === '42501');
    }
    await as('authenticated');
    await assert.rejects(query('select public.get_friend_rivalries()'), /unauthenticated/);
    for (const role of ['anon', 'authenticated', 'service_role']) {
      await as(role, users[0]);
      await assert.rejects(query('select * from dominonline_private.online_match_participants'), e => e.code === '42501');
    }
    console.log('PASS: authenticated-only RPC, null caller denied, private participants inaccessible');
    await as('postgres');
    await db.exec("delete from dominonline_private.online_match_results where match_id='aaaaaaaa-aaaa-aaaa-aaaa-aaaaaaaaaaaa'");
    assert.equal((await query('select count(*)::int as n from dominonline_private.online_match_participants'))[0].n, 12);
    console.log('PASS: deleting a result cascades to its participants');
    const bots = await record('e', 0, [users[0], 'bot', users[1], 'bot'], {mode: 'friends_vs_bots', bot_seats: [1, 3]});
    assert.equal(bots.recorded, true); assert.equal(bots.rated, false);
    const mine = (await rivalries()).find(r => r.friend_id === users[1]);
    assert.deepEqual(mine, {friend_id: users[1], my_wins: 1, their_wins: 1, together_games: 2, together_wins: 2});
    await as('postgres');
    assert.equal((await query("select count(*)::int as n from dominonline_private.online_match_participants where match_id='eeeeeeee-eeee-eeee-eeee-eeeeeeeeeeee'"))[0].n, 2);
    console.log('PASS: friends-vs-bots records human partners only and preserves unrated behavior');
    assert.equal((await record('f', 3)).error, 'result_invalid');
    await as('postgres');
    assert.equal((await query("select count(*)::int as n from dominonline_private.online_match_participants where match_id='ffffffff-ffff-ffff-ffff-ffffffffffff'"))[0].n, 0);
    console.log('PASS: rejected results do not persist participants');
  } finally { await db.close(); }
}
main().catch(error => { console.error(error); process.exit(1); });
