const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { createRequire } = require('node:module');
// Usage: node supabase/tests/run-local-bring-friend.cjs Saved/GoogleSignin/pglite-deps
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
    await db.query("select set_config('request.jwt.claim.sub', $1, false)", [n ? id(n) : '']);
    await db.exec(`set role ${role}`);
  }
  const claim = async (n, friend) => { await login(n); return (await q('select public.claim_bring_friend_reward($1) r', [id(friend)]))[0].r; };
  const list = async n => { await login(n); return (await q('select public.get_bring_friend_rewards() r'))[0].r; };
  async function matches(a, b, count, first = '2026-11-28T12:00:00Z') {
    await login(0, 'postgres');
    for (let i = 0; i < count; i++) {
      const match = (await q(`insert into dominonline_private.online_match_results
        (match_id, finalization_id, winner_team, rating_changes, completed_at)
        values(gen_random_uuid(), gen_random_uuid()::text, 0, '[]', $1::timestamptz + $2 * interval '1 hour') returning match_id`, [first, i]))[0].match_id;
      await q(`insert into dominonline_private.online_match_participants values($1,$2,0,true),($1,$3,1,false)`, [match, id(a), id(b)]);
    }
  }
  try {
    await db.exec(foundation);
    const dir = path.join(__dirname, '..', 'migrations');
    for (const file of fs.readdirSync(dir).filter(f => f.endsWith('.sql')).sort()) await db.exec(fs.readFileSync(path.join(dir, file), 'utf8'));
    assert.equal((await q("select to_regprocedure('public.get_bring_friend_rewards()') is not null present"))[0].present, true, 'bring-friend RPC must exist');
    for (let n = 1; n <= 20; n++) {
      await q(`insert into auth.users(id,email,raw_user_meta_data,is_anonymous) values($1,$2,$3,$4)`,
        [id(n), `bring${n}@example.invalid`, {username: `bring${n}`, display_name: `Bring ${n}`}, n === 20]);
      await q('update public.profiles set created_at=$2, coins=0 where id=$1', [id(n), n <= 3 ? '2026-01-01T00:00:00Z' : '2026-11-20T00:00:00Z']);
    }
    await db.exec(`insert into public.friendships(requester,addressee,status) values
      ('${id(1)}','${id(4)}','accepted'),('${id(5)}','${id(1)}','accepted'),
      ('${id(2)}','${id(4)}','accepted'),('${id(1)}','${id(6)}','accepted'),
      ('${id(1)}','${id(20)}','accepted')`);
    await matches(1,4,2);
    assert.equal((await list(1))[0].shared_matches, 2);
    assert.equal((await claim(1,4)).error, 'bring_friend_not_eligible');
    await matches(1,4,1, '2026-11-29T12:00:00Z');
    assert.equal((await list(1)).find(r => r.friend_id === id(4)).claimable, true);
    assert.equal((await list(4)).find(r => r.friend_id === id(1)).claimable, true);
    assert.deepEqual(await claim(4,1), {claimed:true, coins:100, coin_balance:100});
    assert.deepEqual(await claim(1,4), {claimed:true, coins:100, coin_balance:100});
    assert.deepEqual(await claim(1,4), {already_claimed:true});
    assert.equal((await list(1)).find(r => r.friend_id === id(4)).claimed, true);
    console.log('PASS: two matches rejected; three matches, both directions, both claims, idempotent retry');
    await matches(2,4,3);
    assert.equal((await claim(2,4)).error, 'bring_friend_not_eligible');
    assert.equal((await list(2)).length, 0);
    await matches(1,5,3, '2026-12-10T00:00:00Z');
    assert.equal((await claim(1,5)).error, 'bring_friend_not_eligible');
    await matches(1,7,3);
    assert.equal((await claim(1,7)).error, 'bring_friend_not_eligible');
    await matches(1,20,3);
    assert.equal((await claim(20,1)).error, 'bring_friend_not_eligible');
    assert.equal((await claim(1,20)).error, 'bring_friend_not_eligible');
    await assert.rejects(list(20), /anonymous|not_eligible/);
    console.log('PASS: second inviter, old account, non-friend and anonymous sides denied');
    for (let n = 8; n <= 12; n++) {
      await login(0, 'postgres');
      await q("insert into public.friendships(requester,addressee,status) values($1,$2,'accepted')", [id(1),id(n)]);
      await matches(1,n,3);
      if (n < 12) {
        assert.equal((await claim(n,1)).claimed, true); // reserve inviter slots even before inviter claims
      }
      else {
        assert.equal((await claim(1,n)).error, 'bring_friend_limit');
        assert.equal((await claim(n,1)).error, 'bring_friend_limit');
        assert.equal((await list(1)).some(r => r.friend_id === id(n)), false);
      }
    }
    for (let n = 8; n <= 11; n++) assert.equal((await claim(1,n)).claimed, true, 'reserved inviter reward stays claimable at cap');
    await login(0, 'postgres');
    assert.equal(Number((await q('select coins from public.profiles where id=$1', [id(1)]))[0].coins), 500);
    assert.equal(Number((await q("select count(*) n from public.coin_transactions where reference_id like 'bring_friend:%'"))[0].n), 10);
    assert.equal(Number((await q("select count(distinct reference_id) n from public.coin_transactions where reference_id like 'bring_friend:%'"))[0].n), 10);
    console.log('PASS: sixth relation denied from either side; ledger references unique and no double coins');
    for (const n of [13,14,15,16,17,18,19]) {
      await q("insert into public.friendships(requester,addressee,status) values($1,$2,$3)", [id(3),id(n),n === 16 ? 'pending' : 'accepted']);
    }
    await q("update public.profiles set created_at='2026-11-14T12:00:00Z' where id=$1", [id(13)]);
    await q("update public.profiles set created_at='2026-11-14T11:59:59Z' where id=$1", [id(14)]);
    await q("update public.profiles set created_at='2026-11-29T12:00:00Z' where id=$1", [id(15)]);
    await q("update public.profiles set created_at=now() - interval '1 day' where id=$1", [id(17)]);
    await q("update public.profiles set created_at='2026-11-01T00:00:00Z' where id=$1", [id(18)]);
    for (const n of [13,14,15,16,19]) await matches(3,n,3);
    await matches(3,18,3,'2026-11-15T00:00:00Z');
    assert.equal((await claim(3,13)).claimed, true, 'exactly 14 days is inclusive');
    assert.equal((await claim(3,14)).error, 'bring_friend_not_eligible', '14 days plus one second rejected');
    assert.equal((await claim(3,15)).error, 'bring_friend_not_eligible', 'profile created after first shared match rejected');
    assert.equal((await claim(3,16)).error, 'bring_friend_not_eligible', 'pending friendship rejected');
    const unplayed = (await list(3)).find(r => r.friend_id === id(17));
    assert.deepEqual(unplayed, {friend_id:id(17), shared_matches:0, needed:3, claimable:false, claimed:false});
    assert.equal((await claim(18,3)).claimed, true, 'newness evaluated at first shared game, not claim date');
    await login(0,'postgres');
    await q('update public.profiles set coins=9223372036854775807 where id=$1',[id(19)]);
    await assert.rejects(claim(19,3), /Coin balance outside bigint range/);
    await login(0,'postgres');
    assert.equal(Number((await q('select count(*) n from dominonline_private.bring_friend_relations where new_user=$1',[id(19)]))[0].n),0);
    await q('update public.profiles set coins=0 where id=$1',[id(19)]);
    assert.equal((await claim(19,3)).claimed,true, 'failed coin award rolls back relation and claim together');
    console.log('PASS: 14-day boundary, first-match date, zero progress, pending friendship and atomic award rollback');
    await login(0,'postgres');
    await q('delete from auth.users where id=$1',[id(8)]);
    assert.equal((await claim(1,12)).error, 'bring_friend_limit', 'account deletion must not reset lifetime inviter cap');
    console.log('PASS: account deletion remains possible and does not reset lifetime inviter cap');
    await login(0,'postgres');
    await q("update auth.users set banned_until=now() + interval '1 day' where id=$1",[id(19)]);
    assert.equal((await claim(19,3)).error,'bring_friend_not_eligible','banned caller cannot claim');
    assert.equal((await claim(3,19)).error,'bring_friend_not_eligible','banned friend cannot qualify');
    await assert.rejects(list(19),/bring_friend_not_eligible/);
    assert.equal((await list(3)).some(r => r.friend_id === id(19)),false);
    console.log('PASS: existing account ban policy enforced for both sides');
    for (const role of ['anon','service_role']) {
      await login(1, role);
      await assert.rejects(q('select public.get_bring_friend_rewards()'), e => e.code === '42501');
      await assert.rejects(q('select public.claim_bring_friend_reward($1)', [id(4)]), e => e.code === '42501');
    }
    await login(0);
    await assert.rejects(q('select public.get_bring_friend_rewards()'), /unauthenticated/);
    assert.equal((await q('select public.claim_bring_friend_reward($1) r', [id(4)]))[0].r.error, 'unauthenticated');
    for (const table of ['bring_friend_relations','bring_friend_claims']) {
      await login(1);
      await assert.rejects(q(`select * from dominonline_private.${table}`), e => e.code === '42501');
    }
    await assert.rejects(q('select * from dominonline_private.bring_friend_candidate($1,$2)',[id(1),id(4)]),e => e.code === '42501');
    await login(1);
    await db.query("select set_config('request.jwt.claims', $1, false)", [JSON.stringify({is_anonymous:true})]);
    assert.equal((await q('select public.claim_bring_friend_reward($1) r',[id(4)]))[0].r.error,'bring_friend_not_eligible');
    await assert.rejects(q('select public.get_bring_friend_rewards()'),/bring_friend_not_eligible/);
    console.log('PASS: authenticated-only RPCs, missing caller and private ledger access denied');
  } finally { await db.close(); }
}
main().catch(e => { console.error(e); process.exitCode = 1; });
