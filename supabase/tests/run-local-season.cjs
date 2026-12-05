const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { createRequire } = require('node:module');
// Usage: node supabase/tests/run-local-season.cjs Saved/GoogleSignin/pglite-deps
// Novruz season (20261202300000_novruz_season.sql): XP hooks, caps, bonus day, claims, pass, community goal, windows.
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
    await db.query("select set_config('request.jwt.claims', '', false)");
    await db.query("select set_config('request.jwt.claim.sub', $1, false)", [n ? id(n) : '']);
    await db.exec(`set role ${role}`);
  }
  const status = async n => { await login(n); return (await q('select public.get_season_status() r'))[0].r; };
  const claim = async n => { await login(n); return (await q('select public.claim_season_rewards() r'))[0].r; };
  const progress = async n => { await login(0, 'postgres');
    return (await q("select * from dominonline_private.season_progress where season_key='novruz_2027' and user_id=$1", [id(n)]))[0]; };
  const community = async () => { await login(0, 'postgres');
    return Number((await q("select progress from dominonline_private.season_community where season_key='novruz_2027'"))[0].progress); };
  async function online(winner, loser) {
    await login(0, 'postgres');
    const match = (await q(`insert into dominonline_private.online_match_results
      (match_id, finalization_id, winner_team, rating_changes, completed_at)
      values(gen_random_uuid(), gen_random_uuid()::text, 0, '[]', now()) returning match_id`))[0].match_id;
    await q('insert into dominonline_private.online_match_participants values($1,$2,0,true),($1,$3,1,false)', [match, id(winner), id(loser)]);
    return match;
  }
  async function offline(n, won) {
    await login(0, 'postgres');
    const m = (await q('insert into dominonline_private.offline_matches(user_id) values($1) returning id', [id(n)]))[0].id;
    await q("update dominonline_private.offline_matches set status='finished', finished_at=now(), won=$2 where id=$1", [m, won]);
  }
  async function task(n, key) {
    await login(0, 'postgres');
    await q("insert into dominonline_private.daily_task_claims(user_id, task_day, task_key) values($1, (now() at time zone 'Asia/Baku')::date, $2)", [id(n), key]);
  }
  const shiftSeason = async (startsDays, endsDays, claimDays) => { await login(0, 'postgres');
    await q(`update public.season_definitions set starts_at=now()+($1||' days')::interval, ends_at=now()+($2||' days')::interval,
      claim_until=now()+($3||' days')::interval where season_key='novruz_2027'`, [String(startsDays), String(endsDays), String(claimDays)]); };
  try {
    await db.exec(foundation);
    const dir = path.join(__dirname, '..', 'migrations');
    for (const file of fs.readdirSync(dir).filter(f => f.endsWith('.sql')).sort()) {
      try { await db.exec(fs.readFileSync(path.join(dir, file), 'utf8')); }
      catch (e) { throw new Error(`${file}: ${e.message}`); }
    }
    for (let n = 1; n <= 9; n++) {
      await q('insert into auth.users(id,email,raw_user_meta_data,is_anonymous) values($1,$2,$3,$4)',
        [id(n), `season${n}@example.invalid`, {username: `season${n}`, display_name: `Season ${n}`}, n === 6]);
    }
    await q('update public.profiles set coins=0');
    await q("update public.season_definitions set bonus_weekday=null where season_key='novruz_2027'");
    // Other seasons (Yeni il, 20261202500000) have their own test; keep this one independent of the real date.
    await q("update public.season_definitions set is_enabled=false where season_key<>'novruz_2027'");

    // Before March 2027 nothing is visible and nothing earns; the next season is announced.
    let s = await status(1);
    assert.equal(s.season, null);
    assert.equal(s.next.season_key, 'novruz_2027');
    await online(1, 2);
    assert.equal(await progress(1), undefined, 'no XP outside the season window');
    assert.equal((await claim(1)).error, 'season_closed');
    console.log('PASS: off-season status announces Novruz, earns nothing, claim closed');

    await shiftSeason(-1, 20, 30);
    await online(1, 2);
    assert.equal((await progress(1)).xp, 35, 'online finish 20 + win 15');
    assert.equal((await progress(2)).xp, 20, 'online finish only');
    assert.equal(await community(), 2);
    await login(0, 'postgres');
    const dup = (await q("select dominonline_private.season_award($1,'online','dup-ref',true) a, dominonline_private.season_award($1,'online','dup-ref',true) b", [id(1)]))[0];
    assert.equal(dup.a, 35); assert.equal(dup.b, 0, 'same reference never pays twice');
    assert.equal((await progress(1)).xp, 70);
    await online(1, 6);
    assert.equal(await progress(6), undefined, 'guest earns nothing');
    assert.equal((await progress(1)).xp, 105);
    await offline(1, true);
    assert.equal((await progress(1)).xp, 120, 'computer finish 10 + win 5');
    await offline(1, false);
    assert.equal((await progress(1)).xp, 130);
    await task(1, 'play_matches');
    assert.equal((await progress(1)).xp, 155, 'daily task 25');
    assert.equal((await progress(1)).matches, 5);
    assert.equal((await progress(1)).wins, 4);
    console.log('PASS: online, computer and daily-task XP; idempotent references; guest excluded');

    const before = await community();
    for (let i = 0; i < 20; i++) await online(3, 4);
    const p3 = await progress(3), p4 = await progress(4);
    assert.equal(p3.xp, 300); assert.equal(p3.day_match_xp, 300); assert.equal(p3.matches, 20);
    assert.equal(p4.xp, 300);
    assert.equal(await community() - before, 9 + 15, 'only XP-earning matches fill the community meter');
    await task(3, 'win_match');
    assert.equal((await progress(3)).xp, 325, 'tasks are outside the match cap');
    s = await status(3);
    assert.equal(s.me.tier, 2); assert.equal(s.me.today_match_xp, 300); assert.equal(s.me.daily_match_xp_cap, 300);
    assert.equal(s.season.earning, true); assert.equal(s.season.bonus_today, false);
    console.log('PASS: daily match cap 300, community anti-farm, tier math');

    await login(0, 'postgres');
    await q("update public.season_definitions set bonus_weekday=extract(isodow from (now() at time zone 'Asia/Baku'))::int where season_key='novruz_2027'");
    s = await status(4);
    assert.equal(s.season.bonus_today, true); assert.equal(s.me.daily_match_xp_cap, 600);
    for (let i = 0; i < 10; i++) await online(4, 5);
    assert.equal((await progress(4)).xp, 600, 'Tuesday bonus doubles XP and the cap');
    assert.equal((await progress(5)).xp, 400, 'loser on bonus day: 40 per match');
    await q("update public.season_definitions set bonus_weekday=null where season_key='novruz_2027'");
    console.log('PASS: çərşənbə bonus day doubles XP and cap');

    let c = await claim(3);
    assert.deepEqual(c.granted.map(g => g.item_key), ['badge_novruz_2027']);
    assert.equal((await claim(3)).granted.length, 0, 'second claim grants nothing');
    s = await status(3);
    assert.equal(s.tiers.find(t => t.track === 'free' && t.tier === 1).claimed, true);
    assert.equal(s.tiers.find(t => t.track === 'premium' && t.tier === 1).claimed, false);
    assert.equal(s.me.premium, false);
    await login(0, 'postgres');
    await q('update public.profiles set coins=3000 where id=$1', [id(3)]);
    await login(3);
    const receipt = (await q("select public.purchase_cosmetic_with_coins('season_novruz_2027_pass', gen_random_uuid()) r"))[0].r;
    assert.equal(Number(receipt.amount_paid), 2500);
    c = await claim(3);
    assert.deepEqual(c.granted.map(g => g.item_key), ['decor_novruz_xoncha'], 'pass unlocks reached premium tiers retroactively');
    assert.equal(c.status.me.premium, true);
    await login(0, 'postgres');
    assert.equal(Number((await q('select coins from public.profiles where id=$1', [id(3)]))[0].coins), 500, 'claims never touch coins');
    assert.equal(Number((await q("select count(*) n from public.coin_transactions where user_id=$1", [id(3)]))[0].n), 1, 'only the pass purchase moved coins');
    await login(3);
    await q("select public.equip_cosmetic('decor_novruz_xoncha','table_decor')");
    const mine = (await q('select public.get_my_cosmetics() r'))[0].r;
    assert.ok(mine.equipped.some(e => e.category === 'table_decor'), 'season decor can be equipped');
    await assert.rejects(q("select public.purchase_cosmetic_with_coins('decor_novruz_tonqal', gen_random_uuid())"), /cosmetic_purchase_restricted/);
    console.log('PASS: claim free tier, buy pass, retroactive premium, equip, rewards never sold');

    await login(0, 'postgres');
    await q("update public.season_community_stages set target=$1 where season_key='novruz_2027' and stage=1", [await community()]);
    c = await claim(1);
    assert.deepEqual(c.granted.map(g => g.item_key).sort(), ['badge_novruz_2027', 'badge_novruz_birlik'].sort());
    assert.equal(c.status.community.stages[0].reached, true);
    assert.equal(c.status.community.stages[0].claimed, true);
    assert.equal(c.status.community.stages[1].reached, false);
    assert.equal((await claim(7)).granted.length, 0, 'never played: no community reward');
    console.log('PASS: community stage fills and pays everyone who played, not idle accounts');

    await login(6);
    assert.equal((await q('select public.claim_season_rewards() r'))[0].r.error, 'season_auth_required');
    assert.equal((await status(6)).me.guest, true);
    await login(0, 'postgres');
    await q("update auth.users set banned_until=now()+interval '1 day' where id=$1", [id(5)]);
    assert.equal((await claim(5)).error, 'season_auth_required');
    const banned = (await progress(5)).xp;
    await online(5, 1);
    assert.equal((await progress(5)).xp, banned, 'banned players earn nothing');
    console.log('PASS: guests and banned players cannot claim or earn');

    await login(0, 'postgres');
    await assert.rejects(q(`insert into public.season_definitions(season_key,title,starts_at,ends_at,claim_until,tier_xp,max_tier)
      values('overlap_test','X',now(),now()+interval '1 day',now()+interval '2 days',100,10)`), /season_overlap/);
    await q(`insert into public.season_definitions(season_key,title,starts_at,ends_at,claim_until,tier_xp,max_tier,is_enabled)
      values('baku_nights_2027','Bakı gecələri',now()+interval '60 days',now()+interval '90 days',now()+interval '100 days',100,25,true)`);
    console.log('PASS: overlapping seasons rejected; a future season is only a new row');

    await shiftSeason(-30, -1, 10);
    s = await status(2);
    assert.equal(s.season.season_key, 'novruz_2027'); assert.equal(s.season.earning, false);
    const p2 = (await progress(2)).xp;
    await online(2, 1);
    assert.equal((await progress(2)).xp, p2, 'no XP after ends_at');
    assert.deepEqual((await claim(2)).granted.map(g => g.item_key), ['badge_novruz_birlik'], 'tier 0 player who played still gets the community badge');
    await login(0, 'postgres');
    await q('update public.profiles set coins=3000 where id=$1', [id(2)]);
    await login(2);
    await assert.rejects(q("select public.purchase_cosmetic_with_coins('season_novruz_2027_pass', gen_random_uuid())"), /cosmetic_purchase_restricted/);
    await login(0, 'postgres');
    assert.equal(Number((await q('select coins from public.profiles where id=$1', [id(2)]))[0].coins), 3000, 'blocked pass sale rolls back coins');
    await q("update public.season_community_stages set target=1 where season_key='novruz_2027' and stage=2");
    assert.deepEqual((await claim(1)).granted.map(g => g.item_key), ['decor_novruz_samovar'], 'claim window stays open after XP ends');
    await shiftSeason(-40, -20, -1);
    s = await status(1);
    assert.equal(s.season, null); assert.equal(s.next.season_key, 'baku_nights_2027');
    assert.equal((await claim(1)).error, 'season_closed');
    console.log('PASS: earning end, claim window, pass sale closed with coin rollback, next season announced');

    for (const role of ['anon', 'service_role']) {
      await login(1, role);
      await assert.rejects(q('select public.get_season_status()'), e => e.code === '42501');
      await assert.rejects(q('select public.claim_season_rewards()'), e => e.code === '42501');
    }
    await login(0);
    await assert.rejects(q('select public.get_season_status()'), /unauthenticated/);
    await login(1);
    for (const table of ['season_progress', 'season_xp_events', 'season_community', 'season_claims'])
      await assert.rejects(q(`select * from dominonline_private.${table}`), e => e.code === '42501');
    await assert.rejects(q("select dominonline_private.season_award($1,'online','x',true)", [id(1)]), e => e.code === '42501');
    await assert.rejects(q("update public.season_definitions set tier_xp=1"), e => e.code === '42501');
    assert.ok((await q('select count(*) n from public.season_tiers'))[0].n > 0, 'catalog tables are readable');
    await login(0, 'postgres');
    await q('delete from auth.users where id=$1', [id(3)]);
    assert.equal(await progress(3), undefined, 'account deletion removes season rows');
    console.log('PASS: RPC grants, private tables, read-only definitions, account deletion');
  } finally { await db.close(); }
}
main().catch(e => { console.error(e); process.exitCode = 1; });
