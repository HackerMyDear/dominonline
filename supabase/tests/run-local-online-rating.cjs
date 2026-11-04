// Runs the online-results/rating migration against isolated WASM PostgreSQL.
// Usage: node supabase/tests/run-local-online-rating.cjs Saved/GoogleSignin/pglite-deps
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { createRequire } = require('node:module');

async function main() {
  if (!process.argv[2]) throw new Error('Pass the PGlite dependency directory.');
  const dependencyRequire = createRequire(path.join(path.resolve(process.argv[2]), 'package.json'));
  const { PGlite } = dependencyRequire('@electric-sql/pglite');
  const db = new PGlite();
  const users = [
    '00000000-0000-4000-8000-000000000001', '00000000-0000-4000-8000-000000000002',
    '00000000-0000-4000-8000-000000000003', '00000000-0000-4000-8000-000000000004',
  ];
  let checks = 0;
  const pass = name => { checks += 1; console.log('PASS: ' + name); };
  async function as(role, uid = '') {
    await db.exec('reset role');
    await db.query(`select set_config('request.jwt.claim.sub', $1, false)`, [uid]);
    await db.exec(`set role ${role}`);
  }
  async function call(sql, args = []) { return (await db.query(sql, args)).rows; }
  async function privileged(sql, args = []) { await db.exec('reset role'); return call(sql, args); }
  const result = (matchId, winner = 0) => ({
    schema: 1, matchId, finalizationId: `${matchId}:final:v1`, winner, loser: 1 - winner, completedAt: 1762200000000,
    players: users.map((userId, seat) => ({ userId, seat, team: seat % 2 })), finalSetScores: [101, 40], matchWins: [3, 1],
  });
  async function record(payload) {
    await as('service_role');
    return (await call('select public.record_online_match_result($1) as r', [payload]))[0].r;
  }

  try {
    await db.exec(`
      create role anon; create role authenticated; create role service_role bypassrls;
      create schema auth; create schema dominonline_private;
      create table auth.users(id uuid primary key);
      create table public.profiles(id uuid primary key references auth.users(id) on delete cascade, username text, display_name text);
      create table public.user_roles(user_id uuid, role text);
      create function auth.uid() returns uuid language sql stable set search_path = '' as $$
        select nullif(current_setting('request.jwt.claim.sub', true), '')::uuid; $$;
      create table public.reward_calls(user_id uuid, match_id uuid, mode text, xp_source text);
      create function dominonline_private.register_match_reward(target_user uuid, completed_match uuid, match_mode text, xp_source text)
      returns uuid language plpgsql set search_path = '' as $$
      begin insert into public.reward_calls values (target_user, completed_match, match_mode, xp_source); return gen_random_uuid(); end $$;
      grant usage on schema auth, public, dominonline_private to anon, authenticated, service_role;
      grant execute on function auth.uid() to anon, authenticated, service_role;
    `);
    for (const [i, id] of users.entries()) {
      await db.query('insert into auth.users values($1)', [id]);
      await db.query('insert into public.profiles values($1,$2,$3)', [id, `player${i}`, `Oyunçu ${i}`]);
    }
    await db.query(`insert into public.user_roles values($1,'admin')`, [users[3]]);
    const migration = path.join(__dirname, '..', 'migrations', '20261104170000_online_results_rating.sql');
    await db.exec(fs.readFileSync(migration, 'utf8').replace(/notify pgrst, 'reload schema';/, ''));

    for (const role of ['anon', 'authenticated']) {
      await as(role, users[0]);
      await assert.rejects(call('select public.record_online_match_result($1)', [result('a'.repeat(32))]), e => e.code === '42501');
      await assert.rejects(call('select * from public.player_ratings'), e => e.code === '42501');
    }
    pass('players cannot record results or read the rating table directly');

    assert.equal((await record({ ...result('b'.repeat(32)), winner: 2 })).error, 'result_invalid');
    const twins = result('c'.repeat(32)); twins.players[1].userId = users[0];
    assert.equal((await record(twins)).error, 'result_invalid');
    const wrongTeam = result('d'.repeat(32)); wrongTeam.players[1].team = 0;
    assert.equal((await record(wrongTeam)).error, 'result_invalid');
    const stranger = result('e'.repeat(32)); stranger.players[2].userId = '00000000-0000-4000-8000-0000000000ff';
    assert.equal((await record(stranger)).error, 'result_unknown_player');
    pass('malformed results and unknown players are refused');

    const first = await record(result('0123456789abcdef0123456789abcdef', 0));
    assert.equal(first.recorded, true);
    assert.equal(first.match_id, '01234567-89ab-cdef-0123-456789abcdef');
    const after = Object.fromEntries(first.rating_changes.map(c => [c.user_id, c.after]));
    assert.equal(after[users[0]], 1024); assert.equal(after[users[2]], 1024);
    assert.equal(after[users[1]], 976); assert.equal(after[users[3]], 976);
    const rewards = await privileged('select user_id, xp_source from public.reward_calls order by user_id');
    assert.deepEqual(rewards.map(r => r.xp_source), ['online_match_win', 'online_match_complete', 'online_match_win', 'online_match_complete']);
    pass('an even match moves each winner up 24 and each loser down 24 and registers four rewards');

    assert.equal((await record(result('0123456789abcdef0123456789abcdef', 0))).duplicate, true);
    assert.equal((await privileged('select count(*)::int as n from public.reward_calls'))[0].n, 4);
    pass('a resent match is a duplicate and changes nothing');

    const second = await record(result('f'.repeat(32), 1));
    const swing = Object.fromEntries(second.rating_changes.map(c => [c.user_id, c.after - c.before]));
    assert.ok(swing[users[1]] > 24, 'the underdog team gains more than an even win');
    assert.equal(swing[users[0]], -swing[users[1]]);
    pass('an upset pays the underdog more than an even win');

    await as('authenticated', users[0]);
    const mine = (await call('select public.get_my_rating() as r'))[0].r;
    assert.equal(mine.matches, 2); assert.equal(mine.wins, 1); assert.equal(mine.league, 'bronze');
    await as('anon');
    const board = await call('select * from public.get_rating_leaderboard(10)');
    assert.equal(board.length, 3, 'admins are not ranked');
    assert.ok(board[0].rating >= board[1].rating && board[1].rating >= board[2].rating);
    assert.equal(Object.keys(board[0]).includes('user_id'), false);
    pass('players read their own rating and anyone reads the public table without ids or admins');

    console.log(`online rating: ${checks} checks passed`);
  } finally {
    await db.close();
  }
}

main().catch(error => { console.error(error); process.exit(1); });
