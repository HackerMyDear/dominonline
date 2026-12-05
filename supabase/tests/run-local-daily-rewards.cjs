// Runs the daily-rewards migration against isolated WASM PostgreSQL.
// Pass an existing @electric-sql/pglite installation; no hosted DB is touched.
// Usage: node supabase/tests/run-local-daily-rewards.cjs Saved/GoogleSignin/pglite-deps
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { createRequire } = require('node:module');

async function main() {
  if (!process.argv[2]) throw new Error('Pass the PGlite dependency directory.');
  const dependencyRequire = createRequire(path.join(path.resolve(process.argv[2]), 'package.json'));
  const { PGlite } = dependencyRequire('@electric-sql/pglite');
  const db = new PGlite();
  const alice = '11111111-2222-4333-8444-555555555555';
  const bob = 'aaaaaaaa-bbbb-4ccc-8ddd-eeeeeeeeeeee';
  const carol = '12345678-1234-4234-9234-123456789abc';
  const dave = '99999999-8888-4777-8666-555555555555';
  let checks = 0;

  async function identity(uid, role = 'authenticated') {
    await db.exec('reset role');
    await db.query(`select set_config('request.jwt.claim.sub', $1, false)`, [uid || '']);
    await db.exec(`set role ${role}`);
  }
  async function privileged(sql, args = []) {
    await db.exec('reset role');
    return db.query(sql, args);
  }
  async function rpc(name, args = []) {
    const placeholders = args.map((_, i) => '$' + (i + 1)).join(',');
    return (await db.query(`select public.${name}(${placeholders}) as result`, args)).rows[0].result;
  }
  async function denied(sql, args = []) {
    await assert.rejects(db.query(sql, args), error => error.code === '42501');
  }
  async function coins(uid) {
    return Number((await privileged('select coins from public.profiles where id=$1', [uid])).rows[0].coins);
  }
  function pass(name) { checks += 1; console.log('PASS: ' + name); }

  try {
    // Minimal stand-ins for the profile and coin foundations the migration builds on.
    await db.exec(`
      create role anon;
      create role authenticated;
      create role service_role bypassrls;
      create schema auth;
      create schema dominonline_private;
      create table auth.users(id uuid primary key);
      create table public.profiles(id uuid primary key references auth.users(id) on delete cascade, coins bigint not null default 0);
      create function auth.uid() returns uuid language sql stable set search_path = '' as $$
        select nullif(current_setting('request.jwt.claim.sub', true), '')::uuid;
      $$;
      create table public.coin_transactions(id serial primary key, user_id uuid not null, amount bigint not null,
        source text not null, reference_id text, balance_after bigint not null);
      create unique index coin_transactions_event_key on public.coin_transactions(user_id, source, reference_id);
      create function dominonline_private.apply_coins(target_user uuid, delta bigint, award_source text, event_reference text default null)
      returns table(transaction_id integer, coin_balance bigint) language plpgsql security invoker set search_path = '' as $$
      declare next_balance bigint; written integer;
      begin
        select p.coins + delta into next_balance from public.profiles p where p.id = target_user for update;
        insert into public.coin_transactions(user_id, amount, source, reference_id, balance_after)
        values (target_user, delta, award_source, event_reference, next_balance) returning id into written;
        update public.profiles p set coins = next_balance where p.id = target_user;
        return query select written, next_balance;
      end $$;
      revoke all on function dominonline_private.apply_coins(uuid,bigint,text,text) from public;
      grant usage on schema auth, public, dominonline_private to anon, authenticated, service_role;
      grant execute on function auth.uid() to anon, authenticated, service_role;
    `);
    for (const id of [alice, bob, carol, dave]) {
      await privileged('insert into auth.users(id) values($1)', [id]);
      await privileged('insert into public.profiles(id) values($1)', [id]);
    }
    const migration = path.join(__dirname, '..', 'migrations', '20261104160000_daily_rewards_achievements.sql');
    await db.exec(fs.readFileSync(migration, 'utf8').replace(/notify pgrst, 'reload schema';/, ''));
    const graceMigration = path.join(__dirname, '..', 'migrations', '20261201110000_daily_streak_grace.sql');
    await db.exec(fs.readFileSync(graceMigration, 'utf8'));

    await identity(null, 'anon');
    for (const [name, args] of [['get_my_daily_status', []], ['claim_daily_reward', []], ['claim_daily_task', ['win_match']],
      ['get_my_achievement_claims', []], ['claim_achievement', ['first_win']]]) {
      const placeholders = args.map((_, i) => '$' + (i + 1)).join(',');
      await denied(`select public.${name}(${placeholders})`, args);
    }
    await identity(alice);
    for (const table of ['dominonline_private.daily_reward_claims', 'dominonline_private.daily_task_claims', 'dominonline_private.achievement_claims']) {
      await denied(`select * from ${table}`);
    }
    await denied(`select dominonline_private.apply_coins($1, 1000, 'daily_reward', 'x')`, [alice]);
    pass('anonymous calls, claim tables and the coin writer are closed to players');

    await identity('ffffffff-ffff-4fff-8fff-ffffffffffff');
    assert.equal((await rpc('claim_daily_reward')).error, 'daily_auth_required');
    pass('a token without a profile cannot claim');

    await identity(alice);
    let status = await rpc('get_my_daily_status');
    assert.equal(status.claimed_today, false);
    assert.equal(status.streak_day, 1);
    assert.deepEqual(status.ladder.map(Number), [20, 30, 40, 50, 60, 80, 150]);
    assert.equal(status.tasks.length, 3);
    assert.equal(new Set(status.tasks.map(t => t.key)).size, 3);
    pass('a new player sees day 1 of the ladder and three distinct tasks');

    let receipt = await rpc('claim_daily_reward');
    assert.equal(receipt.claimed, true);
    assert.equal(Number(receipt.coins), 20);
    assert.equal(Object.hasOwn(receipt, 'grace_used'), false);
    assert.equal(await coins(alice), 20);
    await identity(alice);
    receipt = await rpc('claim_daily_reward');
    assert.equal(receipt.already_claimed, true);
    assert.equal(await coins(alice), 20);
    await identity(alice);
    assert.equal((await rpc('get_my_daily_status')).claimed_today, true);
    pass('the daily bonus pays once per day');

    await privileged(`insert into dominonline_private.daily_reward_claims(user_id, reward_day, streak_day, coins)
      values ($1, dominonline_private.baku_today() - 1, 3, 40)`, [bob]);
    await identity(bob);
    assert.equal((await rpc('get_my_daily_status')).streak_day, 4);
    receipt = await rpc('claim_daily_reward');
    assert.equal(receipt.streak_day, 4);
    assert.equal(Number(receipt.coins), 50);
    pass('yesterday\'s claim continues the streak');

    await privileged(`insert into dominonline_private.daily_reward_claims(user_id, reward_day, streak_day, coins)
      values ($1, dominonline_private.baku_today() - 2, 6, 80)`, [carol]);
    await identity(carol);
    assert.equal((await rpc('get_my_daily_status')).streak_day, 7);
    receipt = await rpc('claim_daily_reward');
    assert.equal(receipt.streak_day, 7);
    assert.equal(receipt.grace_used, true);
    assert.equal(Number(receipt.coins), 150);
    assert.equal((await privileged(`select grace from dominonline_private.daily_reward_claims
      where user_id=$1 and reward_day=dominonline_private.baku_today()`, [carol])).rows[0].grace, true);
    const afterGrace = await coins(carol);
    await identity(carol);
    receipt = await rpc('claim_daily_reward');
    assert.equal(receipt.already_claimed, true);
    assert.equal(receipt.streak_day, 7);
    assert.equal(Object.hasOwn(receipt, 'grace_used'), false);
    assert.equal(await coins(carol), afterGrace);
    await identity(carol);
    status = await rpc('get_my_daily_status');
    assert.equal(status.claimed_today, true);
    assert.equal(status.streak_day, 7);
    pass('one missed day uses grace, preserves day 7 and pays only once');

    await privileged(`insert into dominonline_private.daily_reward_claims(user_id, reward_day, streak_day, coins)
      values ($1, dominonline_private.baku_today() - 1, 7, 150)`, [dave]);
    await identity(dave);
    assert.equal((await rpc('claim_daily_reward')).streak_day, 1);
    pass('day 7 wraps to day 1 on consecutive days');

    // A grace exactly seven days old has left the rolling cooldown window.
    const scenarios = [
      { name: 'a second miss with grace 2 days ago resets', gap: 2, graceAge: 2, day: 1, grace: false },
      { name: 'an older grace still blocks a second miss within seven days', gap: 2, graceAge: 6, day: 1, grace: false },
      { name: 'two missed days reset even when grace is unused', gap: 3, graceAge: null, day: 1, grace: false },
      { name: 'grace becomes reusable after exactly seven days', gap: 2, graceAge: 7, day: 5, grace: true },
      { name: 'grace remains reusable after more than seven days', gap: 2, graceAge: 8, day: 5, grace: true },
      { name: 'grace also wraps day 7 to day 1', gap: 2, graceAge: null, previousDay: 7, day: 1, grace: true },
      { name: 'a recent grace does not block consecutive claims', gap: 1, graceAge: 3, day: 5, grace: false },
    ];
    for (const [index, scenario] of scenarios.entries()) {
      const uid = `00000000-0000-4000-8000-${String(index + 1).padStart(12, '0')}`;
      await privileged('insert into auth.users(id) values($1)', [uid]);
      await privileged('insert into public.profiles(id) values($1)', [uid]);
      if (scenario.graceAge !== null && scenario.graceAge !== scenario.gap) {
        await privileged(`insert into dominonline_private.daily_reward_claims(user_id, reward_day, streak_day, coins, grace)
          values ($1, dominonline_private.baku_today() - $2::integer, 3, 40, true)`, [uid, scenario.graceAge]);
      }
      await privileged(`insert into dominonline_private.daily_reward_claims(user_id, reward_day, streak_day, coins, grace)
        values ($1, dominonline_private.baku_today() - $2::integer, $3, 50, $4)`,
        [uid, scenario.gap, scenario.previousDay || 4, scenario.graceAge === scenario.gap]);
      await identity(uid);
      status = await rpc('get_my_daily_status');
      assert.equal(status.streak_day, scenario.day, scenario.name + ': predicted day');
      receipt = await rpc('claim_daily_reward');
      assert.equal(receipt.streak_day, scenario.day, scenario.name + ': claimed day');
      assert.equal(receipt.grace_used === true, scenario.grace, scenario.name + ': receipt grace');
      if (!scenario.grace) assert.equal(Object.hasOwn(receipt, 'grace_used'), false);
      assert.equal(Number(receipt.coins), scenario.day === 5 ? 60 : 20);
      const stored = (await privileged(`select grace from dominonline_private.daily_reward_claims
        where user_id=$1 and reward_day=dominonline_private.baku_today()`, [uid])).rows[0];
      assert.equal(stored.grace, scenario.grace, scenario.name + ': stored grace');
      pass(scenario.name);
    }

    await identity(alice);
    status = await rpc('get_my_daily_status');
    const todays = status.tasks.map(t => t.key);
    const notToday = (await privileged('select task_key from public.daily_task_definitions')).rows
      .map(r => r.task_key).find(key => !todays.includes(key));
    await identity(alice);
    assert.equal((await rpc('claim_daily_task', [notToday])).error, 'daily_task_not_today');
    const before = await coins(alice);
    await identity(alice);
    receipt = await rpc('claim_daily_task', [todays[0]]);
    assert.equal(receipt.claimed, true);
    assert.equal(await coins(alice), before + Number(receipt.coins));
    await identity(alice);
    assert.equal((await rpc('claim_daily_task', [todays[0]])).already_claimed, true);
    await identity(alice);
    assert.equal((await rpc('get_my_daily_status')).tasks.find(t => t.key === todays[0]).claimed, true);
    pass('only today\'s tasks pay, once each');

    await identity(alice);
    assert.equal((await rpc('claim_achievement', ['made_up'])).error, 'achievement_unknown');
    const beforeBadge = await coins(alice);
    await identity(alice);
    receipt = await rpc('claim_achievement', ['legend']);
    assert.equal(Number(receipt.coins), 500);
    assert.equal(await coins(alice), beforeBadge + 500);
    await identity(alice);
    assert.equal((await rpc('claim_achievement', ['legend'])).already_claimed, true);
    await identity(alice);
    assert.deepEqual((await rpc('get_my_achievement_claims')).claimed, ['legend']);
    await identity(bob);
    assert.deepEqual((await rpc('get_my_achievement_claims')).claimed, []);
    pass('achievement coins pay once per account and stay private');

    console.log(`daily rewards: ${checks} checks passed`);
  } finally {
    await db.close();
  }
}

main().catch(error => { console.error(error); process.exit(1); });
