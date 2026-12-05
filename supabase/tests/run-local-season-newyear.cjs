const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { createRequire } = require('node:module');
// Usage: node supabase/tests/run-local-season-newyear.cjs Saved/GoogleSignin/pglite-deps
// Yeni il 2027 season (20261202500000_new_year_season.sql) on the Novruz season engine.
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
  const KEY = 'new_year_2027';
  async function login(n, role = 'authenticated') {
    await db.exec('reset role');
    await db.query("select set_config('request.jwt.claims', '', false)");
    await db.query("select set_config('request.jwt.claim.sub', $1, false)", [n ? id(n) : '']);
    await db.exec(`set role ${role}`);
  }
  const status = async n => { await login(n); return (await q('select public.get_season_status() r'))[0].r; };
  const claim = async n => { await login(n); return (await q('select public.claim_season_rewards() r'))[0].r; };
  const progress = async n => { await login(0, 'postgres');
    return (await q('select * from dominonline_private.season_progress where season_key=$2 and user_id=$1', [id(n), KEY]))[0]; };
  const community = async () => { await login(0, 'postgres');
    return Number((await q('select progress from dominonline_private.season_community where season_key=$1', [KEY]))[0].progress); };
  const coins = async n => { await login(0, 'postgres');
    return Number((await q('select coins from public.profiles where id=$1', [id(n)]))[0].coins); };
  const buy = async (n, item) => { await login(n);
    return (await q('select public.purchase_cosmetic_with_coins($1, gen_random_uuid()) r', [item]))[0].r; };
  async function online(winner, loser) {
    await login(0, 'postgres');
    const match = (await q(`insert into dominonline_private.online_match_results
      (match_id, finalization_id, winner_team, rating_changes, completed_at)
      values(gen_random_uuid(), gen_random_uuid()::text, 0, '[]', now()) returning match_id`))[0].match_id;
    await q('insert into dominonline_private.online_match_participants values($1,$2,0,true),($1,$3,1,false)', [match, id(winner), id(loser)]);
  }
  async function offline(n, won) {
    await login(0, 'postgres');
    const m = (await q('insert into dominonline_private.offline_matches(user_id) values($1) returning id', [id(n)]))[0].id;
    await q("update dominonline_private.offline_matches set status='finished', finished_at=now(), won=$2 where id=$1", [m, won]);
  }
  const shift = async (key, startsDays, endsDays, claimDays) => { await login(0, 'postgres');
    await q(`update public.season_definitions set starts_at=now()+($1||' days')::interval, ends_at=now()+($2||' days')::interval,
      claim_until=now()+($3||' days')::interval where season_key=$4`, [String(startsDays), String(endsDays), String(claimDays), key]); };
  try {
    await db.exec(foundation);
    const dir = path.join(__dirname, '..', 'migrations');
    for (const file of fs.readdirSync(dir).filter(f => f.endsWith('.sql')).sort()) {
      try { await db.exec(fs.readFileSync(path.join(dir, file), 'utf8')); }
      catch (e) { throw new Error(`${file}: ${e.message}`); }
    }
    for (let n = 1; n <= 9; n++) {
      await q('insert into auth.users(id,email,raw_user_meta_data,is_anonymous) values($1,$2,$3,$4)',
        [id(n), `ny${n}@example.invalid`, {username: `newyear${n}`, display_name: `New Year ${n}`}, n === 6]);
    }
    await q('update public.profiles set coins=0');

    // Real calendar: Yeni il earns 15 Dec - 10 Jan (Baku); its claims close before Novruz starts.
    const ny = (await q('select * from public.season_definitions where season_key=$1', [KEY]))[0];
    const nv = (await q("select * from public.season_definitions where season_key='novruz_2027'"))[0];
    assert.equal(ny.starts_at.toISOString(), '2026-12-14T20:00:00.000Z');
    assert.equal(ny.ends_at.toISOString(), '2027-01-10T20:00:00.000Z');
    assert.ok(ny.claim_until <= nv.starts_at, 'Yeni il claim window ends before Novruz starts');
    assert.equal(ny.premium_item_key, 'season_new_year_2027_pass');
    assert.equal(ny.bonus_weekday, 7); assert.equal(ny.bonus_multiplier, 2);
    const theme = ny.theme;
    assert.equal(theme.countdown_at, '2027-01-01T00:00:00+04:00');
    assert.equal(theme.win_flourish, 'fireworks');
    const stages = await q('select * from public.season_community_stages where season_key=$1 order by stage', [KEY]);
    assert.equal(stages.length, 4);
    assert.ok(theme.cafe_decor.every(d => d.stage >= 0 && d.stage <= stages.length), 'cafe decor stages exist');
    let last = ny.starts_at;
    for (const c of theme.chapters) { const at = new Date(c.starts_at); assert.ok(at >= last && at < ny.ends_at, c.key); last = at; }
    const rows = await q(`select t.track, t.tier, i.item_key, i.is_purchasable_with_coins, i.metadata ->> 'season' season
      from public.season_tiers t join public.cosmetic_items i on i.item_key=t.item_key where t.season_key=$1
      union all select 'community', g.stage, i.item_key, i.is_purchasable_with_coins, i.metadata ->> 'season'
      from public.season_community_stages g join public.cosmetic_items i on i.item_key=g.item_key where g.season_key=$1`, [KEY]);
    assert.equal(rows.length, 24);
    assert.ok(rows.every(r => !r.is_purchasable_with_coins && r.season === KEY), 'rewards: season-tagged, never sold');
    assert.ok(rows.every(r => r.tier <= ny.max_tier));
    assert.equal(new Set(rows.map(r => r.item_key)).size, rows.length, 'every reward is its own item');
    const pass = (await q("select * from public.cosmetic_items where item_key='season_new_year_2027_pass'"))[0];
    assert.equal(Number(pass.coin_price), 2000); assert.equal(pass.is_purchasable_with_coins, true);
    assert.equal(new Date(pass.metadata.sale_from).getTime(), ny.starts_at.getTime());
    const saleTo = new Date(pass.metadata.sale_to);
    assert.ok(saleTo < ny.ends_at && ny.ends_at - saleTo <= 1000, 'pass sale ends with the season');
    for (const base of await q("select metadata ->> 'base_mesh' b, category from public.cosmetic_items where metadata ->> 'season'=$1 and metadata ? 'base_mesh'", [KEY]))
      assert.ok(base.b.startsWith(base.category + '_'), `base mesh ${base.b} keeps its slot`);
    if (Date.now() < ny.starts_at.getTime()) {
      const s0 = await status(1);
      assert.equal(s0.season, null); assert.equal(s0.next.season_key, KEY, 'before 15 Dec the menu announces Yeni il');
    }
    console.log('PASS: real dates, no clash with Novruz, catalog, theme, pass sale window');

    await login(0, 'postgres');
    await q('update public.season_definitions set is_enabled=false where season_key<>$1', [KEY]);
    await q('update public.season_definitions set bonus_weekday=null where season_key=$1', [KEY]);
    await shift(KEY, -1, 20, 30);
    let s = await status(1);
    assert.equal(s.season.season_key, KEY); assert.equal(s.season.earning, true);
    assert.equal(s.season.theme.win_flourish, 'fireworks');
    assert.equal(s.tiers.length, 20); assert.equal(s.community.stages.length, 4);
    await online(1, 2);
    await offline(1, true);
    assert.equal((await progress(1)).xp, 35 + 15);
    assert.equal((await progress(2)).xp, 20);
    assert.equal(await community(), 3);
    await online(1, 6);
    assert.equal(await progress(6), undefined, 'guest earns nothing');
    console.log('PASS: Yeni il earns from online and computer matches; guests excluded');

    await login(0, 'postgres');
    await q("update public.season_definitions set bonus_weekday=extract(isodow from (now() at time zone 'Asia/Baku'))::int where season_key=$1", [KEY]);
    s = await status(3);
    assert.equal(s.season.bonus_today, true); assert.equal(s.me.daily_match_xp_cap, 600);
    for (let i = 0; i < 10; i++) await online(3, 4);
    assert.equal((await progress(3)).xp, 600, 'Sunday doubles XP (70 a win) up to the doubled cap');
    await login(0, 'postgres');
    await q('update public.season_definitions set bonus_weekday=null where season_key=$1', [KEY]);
    console.log('PASS: Sunday family-day bonus');

    await q('update dominonline_private.season_progress set xp=2500 where season_key=$1 and user_id=$2', [KEY, id(3)]);
    let c = await claim(3);
    assert.equal(c.granted.length, 10, 'every free tier up to 25');
    assert.ok(c.granted.some(g => g.item_key === 'decor_new_year_yolka'));
    assert.equal(c.status.me.tier, 25);
    await login(0, 'postgres');
    await q('update public.profiles set coins=2500 where id=$1', [id(3)]);
    await assert.rejects(buy(3, 'decor_new_year_qar_qlobusu'), /cosmetic_purchase_restricted/);
    await login(0, 'postgres');
    await q("update public.season_definitions set is_enabled=true where season_key='novruz_2027'");
    await assert.rejects(buy(3, 'season_novruz_2027_pass'), /cosmetic_purchase_restricted/, 'Novruz pass is not sold during Yeni il');
    assert.equal(await coins(3), 2500);
    assert.equal(Number((await buy(3, 'season_new_year_2027_pass')).amount_paid), 2000);
    c = await claim(3);
    assert.equal(c.granted.length, 10, 'pass unlocks every premium tier retroactively');
    assert.ok(c.granted.every(g => g.kind === 'premium'));
    assert.equal(await coins(3), 500, 'claims never touch coins');
    await login(3);
    await q("select public.equip_cosmetic('cloth_new_year_bayram','table_cloth')");
    await q("select public.equip_cosmetic('tile_back_new_year_qizil','tile_back')");
    const mine = (await q('select public.get_my_cosmetics() r'))[0].r;
    assert.ok(mine.equipped.some(e => e.category === 'table_cloth') && mine.equipped.some(e => e.category === 'tile_back'));
    console.log('PASS: full free track, pass purchase, retroactive premium track, equip cloth and tile back');

    const now = await community();
    await login(0, 'postgres');
    await q('update public.season_community_stages set target=$2 where season_key=$1 and stage<=3', [KEY, now]);
    c = await claim(1);
    assert.deepEqual(c.granted.filter(g => g.kind === 'community').map(g => g.item_key),
      ['badge_new_year_birlik', 'name_new_year_birlik', 'tile_back_new_year_birlik']);
    assert.equal(c.status.community.stages[3].reached, false);
    await login(0, 'postgres');
    await q('update public.season_community_stages set target=$2 where season_key=$1 and stage=4', [KEY, now]);
    assert.deepEqual((await claim(1)).granted.map(g => g.item_key), ['decor_new_year_qar_qlobusu'], 'snow globe for everyone who played');
    assert.equal((await claim(7)).granted.length, 0, 'idle account gets nothing');
    console.log('PASS: four community stages up to the snow globe; idle accounts excluded');

    await shift(KEY, -27, -1, 13);
    s = await status(2);
    assert.equal(s.season.season_key, KEY); assert.equal(s.season.earning, false);
    const before = (await progress(2)).xp;
    await online(2, 1);
    assert.equal((await progress(2)).xp, before, 'no XP after 10 January');
    await login(0, 'postgres');
    await q('update public.profiles set coins=3000 where id=$1', [id(2)]);
    await assert.rejects(buy(2, 'season_new_year_2027_pass'), /cosmetic_purchase_restricted/);
    assert.equal(await coins(2), 3000, 'late pass purchase rolls back coins');
    assert.ok((await claim(2)).granted.length >= 1, 'claim window stays open after earning ends');
    await login(0, 'postgres');
    await q("update public.season_definitions set is_enabled=true where season_key='novruz_2027'");
    await shift(KEY, -40, -15, -1);
    s = await status(1);
    assert.equal(s.season, null); assert.equal(s.next.season_key, 'novruz_2027', 'after Yeni il the menu announces Novruz');
    assert.equal((await claim(1)).error, 'season_closed');
    console.log('PASS: earning end, late pass refused with rollback, claim window, hand-over to Novruz');
  } finally { await db.close(); }
}
main().catch(e => { console.error(e); process.exitCode = 1; });
