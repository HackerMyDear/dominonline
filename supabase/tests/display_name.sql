-- Rollback-only display-name RPC contract.
begin;
create extension if not exists pgtap with schema extensions;
set local search_path = public, extensions;
select no_plan();
insert into auth.users(id,email,raw_user_meta_data,is_anonymous) values
 ('88888888-8888-4888-8888-888888888881','rename-a@example.invalid','{"username":"rename_a","display_name":"Old A"}',false),
 ('88888888-8888-4888-8888-888888888882','rename-b@example.invalid','{"username":"rename_b","display_name":"Old B"}',false),
 ('88888888-8888-4888-8888-888888888883','rename-g@example.invalid','{"username":"rename_g","display_name":"Guest"}',true);
select ok(not has_function_privilege('anon','public.set_my_display_name(text)','EXECUTE'),'anon cannot call rename');
select ok(not has_column_privilege('authenticated','public.profiles','display_name','UPDATE'),'direct update cannot bypass rate limit');
select ok(not has_table_privilege('authenticated','dominonline_private.display_name_changes','INSERT'),'private log cannot be forged');
set local role authenticated;
select set_config('request.jwt.claims','{}',true);
select is(public.set_my_display_name('Name')->>'error','auth_required','missing identity rejected');
select set_config('request.jwt.claim.sub','88888888-8888-4888-8888-888888888883',true);
select is(public.set_my_display_name('Name')->>'error','auth_required','guest rejected');
select set_config('request.jwt.claim.sub','88888888-8888-4888-8888-888888888881',true);
select is(public.set_my_display_name(null)->>'error','name_invalid','null rejected');
select is(public.set_my_display_name('   ')->>'error','name_invalid','blank rejected');
select is(public.set_my_display_name(repeat('a',65))->>'error','name_invalid','overlong rejected');
select is(public.set_my_display_name(E'bad\nname')->>'error','name_invalid','newline rejected');
select is(public.set_my_display_name(E'\tName')->>'error','name_invalid','leading control rejected');
select is(public.set_my_display_name('bad' || chr(127))->>'error','name_invalid','DEL rejected');
select is(public.set_my_display_name('bad' || chr(133))->>'error','name_invalid','C1 control rejected');
select is(public.set_my_display_name('  Əli Şükür  ')->>'display_name','Əli Şükür','trimmed Unicode preserved');
select is(public.set_my_display_name(repeat('ə',64))->>'display_name',repeat('ə',64),'64 Unicode characters accepted');
select is(public.set_my_display_name('A')->>'display_name','A','third change accepted');
select throws_ok($$update public.profiles set display_name='Bypass' where id=auth.uid()$$,'42501',null,'direct profile update denied');
select is(public.set_my_display_name('Fourth')->>'error','name_rate_limited','fourth change refused');
select is((select display_name from public.profiles where id=auth.uid()),'A','limited call leaves profile unchanged');
select set_config('request.jwt.claim.sub','88888888-8888-4888-8888-888888888882',true);
select is(public.set_my_display_name('B')->>'display_name','B','other player has independent budget');
reset role;
update dominonline_private.display_name_changes set changed_at=now()-interval '24 hours' where player_id='88888888-8888-4888-8888-888888888881';
set local role authenticated;
select set_config('request.jwt.claim.sub','88888888-8888-4888-8888-888888888881',true);
select is(public.set_my_display_name('After window')->>'display_name','After window','budget resets at 24 hours');
reset role;
update auth.users set banned_until=now()+interval '1 day' where id='88888888-8888-4888-8888-888888888882';
set local role authenticated;
select set_config('request.jwt.claim.sub','88888888-8888-4888-8888-888888888882',true);
select is(public.set_my_display_name('Banned')->>'error','auth_required','banned player rejected');
reset role;
select * from finish();
rollback;
