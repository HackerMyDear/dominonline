-- Actual database-role tests. All fixture data and deliberate failures roll back.
begin;
create temporary table foundation_results(label text primary key);
grant insert,select on foundation_results to authenticated,anon,service_role;
create temporary table foundation_users(label text primary key,id uuid not null);
insert into foundation_users values('A',gen_random_uuid()),('B',gen_random_uuid());
grant select on foundation_users to authenticated,anon,service_role;
create function pg_temp.check_foundation(passed boolean,label text) returns void
language plpgsql security invoker set search_path='' as $$
begin
    if passed is distinct from true then raise exception 'FAIL: %',label; end if;
    insert into pg_temp.foundation_results values(label);
end $$;
create function pg_temp.deny_foundation(statement text,expected_state text,label text) returns void
language plpgsql security invoker set search_path='' as $$
declare denied boolean := false;
begin
    begin execute statement;
    exception when others then
        if sqlstate <> expected_state then raise exception 'FAIL: % (expected %, received %)',label,expected_state,sqlstate; end if;
        denied := true;
    end;
    perform pg_temp.check_foundation(denied,label);
end $$;
grant execute on function pg_temp.check_foundation(boolean,text),pg_temp.deny_foundation(text,text,text) to authenticated,anon,service_role;
insert into auth.users(id,email,raw_user_meta_data)
select id,'dno-'||id::text||'@example.invalid',jsonb_build_object('username','qa_'||substr(md5(id::text),1,16),
       'display_name','Rollback fixture','role','admin','level',999,'xp',999999,'coins',999999)
from foundation_users;
select pg_temp.check_foundation((select count(*)=2 from public.profiles where id in(select id from foundation_users)), 'Auth trigger creates profiles');
select pg_temp.check_foundation(not exists(select 1 from public.user_roles where user_id in(select id from foundation_users)), 'Metadata creates no role row');
insert into public.user_roles(user_id,role) select id,'admin' from foundation_users where label='B';
select pg_temp.check_foundation((select bool_and(relrowsecurity) from pg_class where oid in('public.user_roles'::regclass,'public.level_definitions'::regclass,'public.xp_transactions'::regclass,'public.profiles'::regclass)), 'RLS enabled on every foundation table');

set local role anon;
select pg_temp.deny_foundation('select public.get_my_role()','42501','Anon role RPC denied');
select pg_temp.deny_foundation('select public.get_my_progression()','42501','Anon progression RPC denied');
select pg_temp.deny_foundation('select * from dominonline_private.apply_xp(gen_random_uuid(),1,''admin_grant'',null)','42501','Anon XP function denied');
reset role;
select set_config('request.jwt.claims',jsonb_build_object('sub',id,'role','authenticated')::text,true) from foundation_users where label='A';
set local role authenticated;
select pg_temp.check_foundation(public.get_my_role()='player','Missing role defaults to Player despite admin metadata');
select pg_temp.check_foundation(not exists(select 1 from public.user_roles),'Cannot read another user admin role');
select pg_temp.check_foundation((select level=1 and total_xp=0 and next_level=2 and next_level_xp=100 from public.get_my_progression()),'Own progression and next threshold');
select pg_temp.check_foundation((select count(*)=1 from public.profiles),'User A can read only own profile');
select pg_temp.deny_foundation('insert into public.user_roles(user_id,role) select id,''admin'' from pg_temp.foundation_users where label=''A''','42501','Client role INSERT denied');
select pg_temp.deny_foundation('update public.user_roles set role=''admin''','42501','Client role UPDATE denied');
select pg_temp.deny_foundation('delete from public.user_roles','42501','Client role DELETE denied');
select pg_temp.deny_foundation('update public.profiles set xp=1','42501','Client direct XP UPDATE denied');
select pg_temp.deny_foundation('update public.profiles set level=2','42501','Client direct Level UPDATE denied');
select pg_temp.deny_foundation('update public.profiles set coins=1','42501','Client direct Coins UPDATE denied');
select pg_temp.deny_foundation('insert into public.xp_transactions(user_id,amount,source,balance_after) select id,1,''admin_grant'',1 from pg_temp.foundation_users where label=''B''','42501','Client XP transaction INSERT denied');
select pg_temp.deny_foundation('update public.xp_transactions set amount=100','42501','Client XP transaction UPDATE denied');
select pg_temp.deny_foundation('delete from public.xp_transactions','42501','Client XP transaction DELETE denied');
select pg_temp.deny_foundation('select * from dominonline_private.apply_xp((select id from pg_temp.foundation_users where label=''B''),100,''admin_grant'',null)','42501','User A cannot award User B XP');
select pg_temp.deny_foundation('insert into public.level_definitions(level,xp_required) values(6,500)','42501','Client curve INSERT denied');
select pg_temp.deny_foundation('update public.level_definitions set xp_required=500 where level=5','42501','Client curve UPDATE denied');
select pg_temp.deny_foundation('delete from public.level_definitions where level=5','42501','Client curve DELETE denied');
reset role;
select set_config('request.jwt.claims',jsonb_build_object('sub',id,'role','authenticated')::text,true) from foundation_users where label='B';
set local role authenticated;
select pg_temp.check_foundation(public.get_my_role()='admin','Provisioned backend role resolves Admin');
select pg_temp.deny_foundation('select * from dominonline_private.apply_xp((select id from pg_temp.foundation_users where label=''B''),100,''admin_grant'',null)','42501','Admin client has no award endpoint');
reset role;
update auth.users set email='changed-'||id::text||'@example.invalid',raw_user_meta_data=raw_user_meta_data||'{"role":"player"}'::jsonb
where id=(select id from foundation_users where label='B');
set local role authenticated;
select pg_temp.check_foundation(public.get_my_role()='admin','Email and metadata changes do not change backend role');
reset role;
select set_config('request.jwt.claims','{}',true);
set local role authenticated;
select pg_temp.deny_foundation('select public.get_my_role()','42501','Role RPC requires Auth UUID');
reset role;

set local role service_role;
select pg_temp.check_foundation(dominonline_private.resolve_level(0)=1 and dominonline_private.resolve_level(99)=1
    and dominonline_private.resolve_level(100)=2 and dominonline_private.resolve_level(399)=4
    and dominonline_private.resolve_level(400)=5 and dominonline_private.resolve_level(519)=5 and dominonline_private.resolve_level(3250)=20
    and dominonline_private.resolve_level(9223372036854775807)=20,'Deterministic thresholds and bigint maximum');
select pg_temp.deny_foundation('select dominonline_private.resolve_level(-1)','22023','Negative XP rejected');
select pg_temp.deny_foundation('select dominonline_private.resolve_level(null)','22023','Null XP rejected');
select pg_temp.deny_foundation('delete from public.level_definitions where level=1','23514','Cannot remove base level');
select pg_temp.deny_foundation('update public.level_definitions set xp_required=450 where level=4','23514','Nonmonotonic curve rejected');
select pg_temp.deny_foundation('select * from dominonline_private.apply_xp(gen_random_uuid(),1,''admin_grant'',null)','22023','Missing target rejected');
select pg_temp.deny_foundation('select * from dominonline_private.apply_xp((select id from pg_temp.foundation_users where label=''A''),0,''admin_grant'',null)','22023','Zero delta rejected');
select pg_temp.deny_foundation('select * from dominonline_private.apply_xp((select id from pg_temp.foundation_users where label=''A''),1,''untrusted'',null)','22023','Unknown source rejected');
select pg_temp.deny_foundation('select * from dominonline_private.apply_xp((select id from pg_temp.foundation_users where label=''A''),-1,''admin_grant'',null)','22003','Negative balance rejected');
select pg_temp.check_foundation((select total_xp=250 and resolved_level=3 from dominonline_private.apply_xp((select id from foundation_users where label='A'),250,'admin_grant','fixture-award')), 'Trusted award derives level');
select pg_temp.check_foundation((select xp=250 and level=3 and coins=0 from public.profiles where id=(select id from foundation_users where label='A')),'Canonical profile updated without coin change');
select pg_temp.check_foundation((select count(*)=1 and min(balance_after)=250 from public.xp_transactions where user_id=(select id from foundation_users where label='A')),'Audit balance written');
select pg_temp.check_foundation((select xp=0 and level=1 from public.profiles where id=(select id from foundation_users where label='B')),'Award leaves other user unchanged');
select pg_temp.deny_foundation('select * from dominonline_private.apply_xp((select id from pg_temp.foundation_users where label=''A''),10,''admin_grant'',''fixture-award'')','23505','Duplicate event reference rejected atomically');
select pg_temp.deny_foundation('update public.xp_transactions set amount=1','42501','Service cannot edit audit transactions');
update public.profiles set level=999 where id=(select id from foundation_users where label='A');
select pg_temp.check_foundation((select level=3 from public.profiles where id=(select id from foundation_users where label='A')),'Client-provided level never trusted even in privileged writes');
select pg_temp.check_foundation((select total_xp=0 and resolved_level=1 from dominonline_private.apply_xp((select id from foundation_users where label='A'),-250,'admin_grant','fixture-correction')),'Trusted negative correction derives base level');
select * from dominonline_private.apply_xp((select id from foundation_users where label='A'),9223372036854775807,'admin_grant','fixture-maximum');
select pg_temp.deny_foundation('select * from dominonline_private.apply_xp((select id from pg_temp.foundation_users where label=''A''),1,''admin_grant'',null)','22003','Bigint overflow prevented');
reset role;

-- Failure AFTER the audit insert proves the entire function rolls back atomically.
create function pg_temp.fail_profile_update() returns trigger language plpgsql as $$
begin raise exception using errcode='23514',message='Deliberate atomicity fixture'; end $$;
create trigger zz_foundation_test_failure before update of xp on public.profiles
for each row execute function pg_temp.fail_profile_update();
set local role service_role;
select pg_temp.deny_foundation('select * from dominonline_private.apply_xp((select id from pg_temp.foundation_users where label=''B''),100,''admin_grant'',''fixture-atomicity'')','23514','Profile failure rolls transaction back');
select pg_temp.check_foundation(not exists(select 1 from public.xp_transactions where user_id=(select id from foundation_users where label='B'))
    and (select xp=0 and level=1 from public.profiles where id=(select id from foundation_users where label='B')),'No partial audit or balance after failure');
reset role;
drop trigger zz_foundation_test_failure on public.profiles;
select set_config('request.jwt.claims',jsonb_build_object('sub',id,'role','authenticated')::text,true) from foundation_users where label='A';
set local role authenticated;
select pg_temp.check_foundation((select level=20 and total_xp=9223372036854775807 and next_level is null and next_level_xp is null from public.get_my_progression()),'Max known level has no next threshold');
reset role;
select jsonb_build_object('passed',count(*),'checks',jsonb_agg(label order by label),'fixtures','rolled back') as verification
from foundation_results;
rollback;
