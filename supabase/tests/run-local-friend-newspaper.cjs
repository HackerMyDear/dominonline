const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { createRequire } = require('node:module');

// Usage: node supabase/tests/run-local-friend-newspaper.cjs Saved/GoogleSignin/pglite-deps
async function main() {
  if (!process.argv[2]) throw new Error('Pass the PGlite dependency directory.');
  const { PGlite } = createRequire(path.join(path.resolve(process.argv[2]), 'package.json'))('@electric-sql/pglite');
  const db = new PGlite();
  const users = Array.from({length: 6}, (_, i) => `00000000-0000-4000-8000-00000000000${i + 1}`);
  const [u1, u2, u3, u4, u5, u6] = users;
  const migration = name => fs.readFileSync(path.join(__dirname, '..', 'migrations', name), 'utf8');
  async function as(role, uid = '') {
    await db.exec('reset role');
    await db.query("select set_config('request.jwt.claim.sub', $1, false)", [uid]);
    await db.exec(`set role ${role}`);
  }
  const query = async (sql, args = []) => (await db.query(sql, args)).rows;
  let serial = 0;
  // seats[i] sits at seat i (team i % 2); hoursAgo sets completed_at.
  async function match(seats, winnerTeam, hoursAgo) {
    await as('postgres');
    const id = `00000000-0000-4000-9000-${String(++serial).padStart(12, '0')}`;
    await db.query(`insert into dominonline_private.online_match_results(match_id, finalization_id, winner_team, rating_changes, completed_at)
      values($1, $2, $3, '[]'::jsonb, now() - make_interval(hours => $4))`, [id, `${id}:final`, winnerTeam, hoursAgo]);
    for (let seat = 0; seat < seats.length; ++seat) if (seats[seat])
      await db.query('insert into dominonline_private.online_match_participants values($1,$2,$3,$4)',
        [id, seats[seat], seat % 2, seat % 2 === winnerTeam]);
  }
  async function paper(uid) {
    await as('authenticated', uid);
    return (await query('select public.get_friend_newspaper() as r'))[0].r;
  }
  const brief = items => items.map(i => [i.kind, i.a.name, i.b ? i.b.name : null, i.n, i.m]);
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
    const names = ['Rəşad', 'Murad', 'Elçin', 'Kamran', 'Aysel', 'Nigar'];
    for (let i = 0; i < users.length; ++i) {
      await db.query('insert into auth.users values($1)', [users[i]]);
      // Aysel has only a username: the name falls back to it.
      await db.query('insert into public.profiles values($1,$2,$3)', [users[i], `user${i + 1}`, i === 4 ? '' : names[i]]);
    }
    await db.exec(migration('20261104170000_online_results_rating.sql'));
    await db.exec(`alter table dominonline_private.online_match_results
      add column bot_seats integer[] not null default '{}', add column rated boolean not null default true,
      add column rewarded boolean not null default true, add column mode text not null default 'online';`);
    await db.exec(migration('20261123120000_online_result_m2.sql'));
    await db.exec(migration('20261201100000_friend_rivalry.sql'));
    await db.exec(migration('20261206100000_friend_newspaper.sql'));
    await db.query("insert into public.friendships values($1,$2,'accepted'),($3,$1,'accepted'),($1,$4,'pending'),($1,$5,'accepted')",
      [u1, u2, u3, u4, u5]);

    let p = await paper(u1);
    assert.deepEqual(p.items, [], 'a quiet week prints an empty paper');
    assert.equal(typeof p.week_start, 'string');
    console.log('PASS: empty week');

    // Murad beats Rəşad twice, then Rəşad wins; then Rəşad + Elçin win three in a row against Murad.
    await match([u1, u2], 1, 30);
    await match([u1, u2], 1, 26);
    await match([u1, u2], 0, 20);
    await match([u1, u2, u3], 0, 10);
    await match([u1, u2, u3], 0, 6);
    await match([u1, u2, u3], 0, 2);
    // Old (8 days) and single-circle matches never count.
    await match([u1, u5], 1, 24 * 8);
    await match([u1, u4], 1, 3);
    await match([u4, u6], 0, 1);

    p = await paper(u1);
    assert.deepEqual(brief(p.items), [
      ['master_of_week', 'Rəşad', null, 4, 6],
      ['best_pair', 'Rəşad', 'Elçin', 3, 3],
      ['revenge', 'Rəşad', 'Murad', 4, 2],
      ['streak', 'Rəşad', null, 4, 0],
      ['most_active', 'Rəşad', null, 6, 0],
    ]);
    assert.equal(p.items[0].a.id, u1);
    console.log('PASS: master, best pair, revenge, streak and most active from the caller view');

    // Murad's circle is only Rəşad: no pair, no revenge (he lost the latest), a rivalry line instead.
    p = await paper(u2);
    assert.deepEqual(brief(p.items), [
      ['master_of_week', 'Rəşad', null, 4, 6],
      ['streak', 'Rəşad', null, 4, 0],
      ['my_rivalry', 'Murad', 'Rəşad', 2, 4],
      ['most_active', 'Rəşad', null, 6, 0],
    ]);
    console.log('PASS: caller-relative circle; rivalry when there is no revenge');

    // Pending friends, strangers and old matches stay out; a username stands in for an empty display name.
    p = await paper(u4);
    assert.deepEqual(p.items, []);
    await match([u1, u5], 0, 1);
    await match([u1, u5], 0, 1);
    p = await paper(u5);
    assert.deepEqual(brief(p.items).find(i => i[0] === 'my_rivalry'), ['my_rivalry', 'user5', 'Rəşad', 0, 2]);
    console.log('PASS: pending/strangers excluded, 8-day-old match excluded, username fallback');

    for (const role of ['anon', 'service_role']) {
      await as(role);
      await assert.rejects(query('select public.get_friend_newspaper()'), e => e.code === '42501');
    }
    await as('authenticated');
    await assert.rejects(query('select public.get_friend_newspaper()'), /unauthenticated/);
    console.log('PASS: authenticated-only, null caller denied');
  } finally { await db.close(); }
}
main().catch(error => { console.error(error); process.exit(1); });
