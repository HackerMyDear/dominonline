// Runs the rewarded-ads migration against isolated WASM PostgreSQL, on top of the daily-rewards
// migration and the economy foundation's real coin ledger and apply_coins. No hosted DB is touched.
// Usage: node supabase/tests/run-local-rewarded-ads.cjs Saved/GoogleSignin/pglite-deps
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
  async function service(name, args) {
    await identity(null, 'service_role');
    return rpc(name, args);
  }
  async function denied(sql, args = []) {
    await assert.rejects(db.query(sql, args), error => error.code === '42501');
  }
  async function coins(uid) {
    return Number((await privileged('select coins from public.profiles where id=$1', [uid])).rows[0].coins);
  }
  async function begin(uid, placement) {
    await identity(uid);
    return rpc('begin_ad_reward', [placement]);
  }
  let transaction = 0;
  async function confirm(uid, grant, tx = 'tx-' + (++transaction)) {
    return service('confirm_ad_reward', [grant, uid, tx, 'ca-app-pub-0000000000000000/0000000000']);
  }
  function pass(name) { checks += 1; console.log('PASS: ' + name); }

  try {
    // Stand-ins for the profile foundation; the coin ledger and apply_coins are the economy
    // foundation's real definitions so the migration's replacement is exercised.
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
      create table public.coin_transactions (
        id uuid primary key default gen_random_uuid(), user_id uuid not null references public.profiles(id) on delete cascade,
        amount bigint not null check(amount<>0), source text not null check(source in ('match_reward','admin_grant','purchase','correction','daily_reward','achievement')),
        reference_id text check(reference_id is null or char_length(reference_id) between 1 and 128),
        balance_after bigint not null check(balance_after>=0), created_at timestamptz not null default now());
      create unique index coin_transactions_event_key on public.coin_transactions(user_id,source,reference_id) where reference_id is not null;
      create function dominonline_private.apply_coins(target_user uuid,delta bigint,award_source text,event_reference text default null)
      returns table(transaction_id uuid,coin_balance bigint)
      language plpgsql security invoker set search_path='' as $$
      declare previous bigint; next_balance numeric; written uuid;
      begin
       if target_user is null or delta is null or delta=0 or award_source is null
          or award_source not in ('match_reward','admin_grant','purchase','correction','daily_reward','achievement')
          or (event_reference is not null and char_length(event_reference) not between 1 and 128) then
          raise exception using errcode='22023',message='Invalid coin transaction'; end if;
       select p.coins into previous from public.profiles p where p.id=target_user for update;
       if not found then raise exception using errcode='22023',message='Profile not found'; end if;
       next_balance:=previous::numeric+delta::numeric;
       insert into public.coin_transactions(user_id,amount,source,reference_id,balance_after)
       values(target_user,delta,award_source,event_reference,next_balance::bigint) returning id into written;
       update public.profiles p set coins=next_balance::bigint where p.id=target_user;
       return query select written,next_balance::bigint;
      end $$;
      revoke all on function dominonline_private.apply_coins(uuid,bigint,text,text) from public,anon,authenticated,service_role;
      grant execute on function dominonline_private.apply_coins(uuid,bigint,text,text) to service_role;
      grant usage on schema auth, public, dominonline_private to anon, authenticated, service_role;
      grant execute on function auth.uid() to anon, authenticated, service_role;
    `);
    for (const id of [alice, bob, carol]) {
      await privileged('insert into auth.users(id) values($1)', [id]);
      await privileged('insert into public.profiles(id) values($1)', [id]);
    }
    for (const file of ['20261104160000_daily_rewards_achievements.sql', '20261105150000_rewarded_ads.sql']) {
      const sql = fs.readFileSync(path.join(__dirname, '..', 'migrations', file), 'utf8');
      await db.exec(sql.replace(/notify pgrst, 'reload schema';/, ''));
    }
    pass('the migration applies on top of the daily rewards and the real coin ledger');

    await privileged('reset role');
    await assert.rejects(privileged(`insert into public.coin_transactions(user_id,amount,source,balance_after) values($1,1,'bogus',1)`, [alice]),
      error => error.code === '23514');
    await assert.rejects(privileged(`select dominonline_private.apply_coins($1, 5, 'bogus', 'x')`, [alice]), error => error.code === '22023');
    await privileged(`select dominonline_private.apply_coins($1, 5, 'daily_reward', 'legacy')`, [carol]);
    assert.equal(await coins(carol), 5);
    pass('the ledger accepts ad_reward, still rejects unknown sources, and old sources still work');

    await identity(null, 'anon');
    for (const [name, args] of [['get_my_ad_status', []], ['begin_ad_reward', ['free_coins']],
      ['get_ad_reward', ['00000000-0000-4000-8000-000000000000']],
      ['confirm_ad_reward', ['00000000-0000-4000-8000-000000000000', alice, 'tx', null]]]) {
      const placeholders = args.map((_, i) => '$' + (i + 1)).join(',');
      await denied(`select public.${name}(${placeholders})`, args);
    }
    await identity(alice);
    await denied(`select public.confirm_ad_reward($1, $2, 'forged', null)`, ['00000000-0000-4000-8000-000000000000', alice]);
    await denied('select * from dominonline_private.ad_reward_grants');
    await denied(`select dominonline_private.apply_coins($1, 1000, 'ad_reward', 'x')`, [alice]);
    await denied(`update public.ad_reward_ladder set coins = 10000`);
    await identity(null, 'service_role');
    await denied(`select public.begin_ad_reward('free_coins')`);
    pass('players cannot confirm, see grants, write coins or change the ladder; the service role cannot open grants');

    await identity('ffffffff-ffff-4fff-8fff-ffffffffffff');
    assert.equal((await rpc('begin_ad_reward', ['free_coins'])).error, 'ad_auth_required');
    assert.equal((await rpc('get_my_ad_status')).error, 'ad_auth_required');
    await identity(alice);
    assert.equal((await rpc('begin_ad_reward', ['jackpot'])).error, 'ad_invalid_placement');
    assert.equal((await rpc('begin_ad_reward', [null])).error, 'ad_invalid_placement');
    pass('unknown accounts and placements are refused');

    await identity(alice);
    let status = await rpc('get_my_ad_status');
    assert.equal(status.free_coins_used, 0);
    assert.equal(status.free_coins_limit, 3);
    assert.deepEqual(status.free_coins_ladder.map(Number), [25, 50, 75]);
    assert.equal(Number(status.next_free_coins), 25);
    assert.equal(status.daily_double_available, false);
    assert.equal(status.day.length, 10);
    pass('a new player is offered 25 coins and no double yet');

    let grant = await begin(alice, 'free_coins');
    assert.equal(Number(grant.coins), 25);
    assert.equal(grant.step, 1);
    assert.equal(await coins(alice), 0);
    await identity(alice);
    assert.equal((await rpc('get_ad_reward', [grant.grant_id])).status, 'pending');
    pass('opening a grant pays nothing');

    let result = await confirm(alice, grant.grant_id, 'tx-first');
    assert.equal(result.result, 'granted');
    assert.equal(Number(result.coins), 25);
    assert.equal(await coins(alice), 25);
    const ledger = (await privileged(`select amount, source, reference_id from public.coin_transactions where user_id=$1`, [alice])).rows;
    assert.deepEqual(ledger.map(r => [Number(r.amount), r.source, r.reference_id]), [[25, 'ad_reward', 'ad:' + grant.grant_id]]);
    await identity(alice);
    const own = await rpc('get_ad_reward', [grant.grant_id]);
    assert.equal(own.status, 'granted');
    assert.equal(Number(own.coins), 25);
    pass('a verified callback pays 25 coins once into the ledger');

    result = await confirm(alice, grant.grant_id, 'tx-first');
    assert.equal(result.result, 'duplicate');
    result = await confirm(alice, grant.grant_id, 'tx-replayed-other');
    assert.equal(result.result, 'already_resolved');
    assert.equal(await coins(alice), 25);
    pass('a replayed callback or a second transaction for the same grant pays nothing');

    await identity(bob);
    assert.equal((await rpc('get_ad_reward', [grant.grant_id])).error, 'ad_grant_not_found');
    result = await confirm(bob, grant.grant_id, 'tx-stolen');
    assert.equal(result.result, 'unknown_grant');
    result = await confirm('ffffffff-ffff-4fff-8fff-ffffffffffff', grant.grant_id, 'tx-ghost');
    assert.equal(result.result, 'unknown_grant');
    pass('another player can neither read nor cash a grant');

    // Two ads opened before either callback: the step is decided at confirmation.
    const second = await begin(alice, 'free_coins');
    const third = await begin(alice, 'free_coins');
    assert.equal(Number(second.coins), 50);
    assert.equal(Number(third.coins), 50);
    assert.equal(Number((await confirm(alice, third.grant_id)).coins), 50);
    assert.equal(Number((await confirm(alice, second.grant_id)).coins), 75);
    assert.equal(await coins(alice), 150);
    pass('the ladder pays 25, 50, 75 in confirmation order');

    assert.equal((await begin(alice, 'free_coins')).error, 'ad_limit_reached');
    await identity(alice);
    status = await rpc('get_my_ad_status');
    assert.equal(status.free_coins_used, 3);
    assert.equal(Number(status.next_free_coins), 0);
    pass('the fourth free-coins ad of the day is refused');

    // A grant opened before the limit was reached and confirmed after it.
    const early = await begin(bob, 'free_coins');
    for (let i = 0; i < 3; i += 1) await confirm(bob, (await begin(bob, 'free_coins')).grant_id);
    assert.equal(await coins(bob), 150);
    result = await confirm(bob, early.grant_id);
    assert.equal(result.result, 'rejected');
    assert.equal(result.reason, 'limit');
    assert.equal(await coins(bob), 150);
    await identity(bob);
    assert.equal((await rpc('get_ad_reward', [early.grant_id])).status, 'rejected');
    pass('a late callback beyond the daily limit is recorded and pays nothing');

    await identity(carol);
    assert.equal((await rpc('begin_ad_reward', ['daily_double'])).error, 'daily_not_claimed');
    const bonus = await rpc('claim_daily_reward');
    assert.equal(Number(bonus.coins), 20);
    status = await rpc('get_my_ad_status');
    assert.equal(status.daily_double_available, true);
    assert.equal(Number(status.daily_double_coins), 20);
    const double = await begin(carol, 'daily_double');
    assert.equal(Number(double.coins), 20);
    const extra = await begin(carol, 'daily_double');
    result = await confirm(carol, double.grant_id);
    assert.equal(result.result, 'granted');
    assert.equal(await coins(carol), 5 + 20 + 20);
    assert.equal((await begin(carol, 'daily_double')).error, 'daily_already_doubled');
    result = await confirm(carol, extra.grant_id);
    assert.equal(result.result, 'rejected');
    assert.equal(await coins(carol), 45);
    await identity(carol);
    status = await rpc('get_my_ad_status');
    assert.equal(status.daily_double_available, false);
    assert.equal(status.daily_double_done, true);
    pass('the daily bonus doubles once, only after it was collected');

    const stale = await begin(carol, 'free_coins');
    await privileged(`update dominonline_private.ad_reward_grants set expires_at = now() - interval '1 minute' where id = $1`, [stale.grant_id]);
    await identity(carol);
    assert.equal((await rpc('get_ad_reward', [stale.grant_id])).status, 'expired');
    result = await confirm(carol, stale.grant_id);
    assert.equal(result.result, 'rejected');
    assert.equal(result.reason, 'expired');
    assert.equal(await coins(carol), 45);
    pass('a callback for an expired grant pays nothing');

    for (const bad of [[null, carol, 'tx', null], [stale.grant_id, carol, '', null], [stale.grant_id, carol, 'x'.repeat(129), null]]) {
      assert.equal((await service('confirm_ad_reward', bad)).result, 'invalid');
    }
    pass('malformed confirmations are refused');

    await privileged(`delete from dominonline_private.ad_reward_grants where user_id = $1`, [carol]);
    for (let i = 0; i < 30; i += 1) assert.ok((await begin(carol, 'free_coins')).grant_id);
    assert.equal((await begin(carol, 'free_coins')).error, 'ad_too_many_requests');
    pass('a player cannot open more than 30 grants a day');

    await privileged(`update dominonline_private.ad_reward_grants set reward_day = reward_day - 3, expires_at = now() - interval '3 days' where user_id = $1`, [carol]);
    assert.ok((await begin(carol, 'free_coins')).grant_id);
    assert.equal(Number((await privileged(`select count(*) from dominonline_private.ad_reward_grants where user_id = $1`, [carol])).rows[0].count), 1);
    pass('pending grants older than two days are cleaned up');

    await privileged(`update public.ad_reward_ladder set coins = 30 where step = 1`);
    await privileged(`insert into public.ad_reward_ladder(step, coins) values (4, 100)`);
    await identity(carol);
    status = await rpc('get_my_ad_status');
    assert.deepEqual(status.free_coins_ladder.map(Number), [30, 50, 75, 100]);
    assert.equal(status.free_coins_limit, 4);
    pass('the operator can retune the ladder without a client build');

    console.log(`All ${checks} rewarded-ads checks passed.`);
  } finally {
    await db.close();
  }
}

main().catch(error => { console.error(error); process.exit(1); });
