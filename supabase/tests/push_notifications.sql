-- Rollback-only pgTAP for 20261122140000_push_notifications.sql (Wave 4 / O8, contract B).
-- Local run: node supabase/tests/run-local-economy-audit.cjs Saved/GoogleSignin/pglite-deps
begin;
create extension if not exists pgtap with schema extensions;
set local search_path=public,extensions;
select no_plan();

create temporary table pu_users(label text primary key,id uuid not null);
insert into pu_users select label,gen_random_uuid() from unnest(array['U1','U2','U3','U4','S','T1','D1','D2','D3']) label;
insert into auth.users(id,email,raw_user_meta_data)
select id,id||'@example.invalid',jsonb_build_object('username','pu_'||lower(label)||substr(replace(id::text,'-',''),1,12),'display_name','Push '||label) from pu_users;
create temporary table pu_out(label text primary key,j jsonb);
-- Fixed Baku times on today's date: noon, 23:30, 08:59, 09:00.
create temporary table pu_time(label text primary key,t timestamptz);
insert into pu_time values
 ('noon',(dominonline_private.baku_today()::timestamp+interval '12 hours') at time zone 'Asia/Baku'),
 ('late',(dominonline_private.baku_today()::timestamp+interval '23 hours 30 minutes') at time zone 'Asia/Baku'),
 ('early',(dominonline_private.baku_today()::timestamp+interval '8 hours 59 minutes') at time zone 'Asia/Baku'),
 ('nine',(dominonline_private.baku_today()::timestamp+interval '9 hours') at time zone 'Asia/Baku');
grant select on pu_users,pu_time to anon,authenticated,service_role;
grant select,insert on pu_out to anon,authenticated,service_role;
create function pg_temp.tok(label text) returns text language sql as $$ select 'fcm-token-'||label||'-0123456789abcdef' $$;
grant execute on function pg_temp.tok(text) to anon,authenticated,service_role;

-- Privileges
select ok(not has_function_privilege('anon','public.register_push_device(text,text,text)','EXECUTE'),'anon cannot register a device');
select ok(not has_function_privilege('authenticated','public.claim_push_batch(integer)','EXECUTE'),'players cannot claim pushes');
select ok(not has_function_privilege('authenticated','public.complete_push_batch(jsonb)','EXECUTE'),'players cannot complete pushes');
select ok(has_function_privilege('service_role','public.claim_push_batch(integer)','EXECUTE'),'service role claims pushes');
select ok(has_function_privilege('service_role','public.complete_push_batch(jsonb)','EXECUTE'),'service role completes pushes');
select ok(not has_function_privilege('service_role','dominonline_private.claim_push_batch_at(integer,timestamptz)','EXECUTE'),'clock-override claim is not exposed');
select ok(not has_function_privilege('authenticated','dominonline_private.enqueue_push(uuid,text,text,text,text,text,timestamptz,jsonb,timestamptz)','EXECUTE'),'enqueue is private');
select ok(not has_table_privilege('authenticated','dominonline_private.push_outbox','SELECT'),'outbox is private');

-- Client RPCs
select set_config('request.jwt.claim.sub',(select id::text from pu_users where label='U1'),true);
set local role authenticated;
insert into pu_out values('bad_token',public.register_push_device('short','android','az'));
insert into pu_out values('bad_platform',public.register_push_device(pg_temp.tok('U1a'),'windows','az'));
insert into pu_out values('bad_locale',public.register_push_device(pg_temp.tok('U1a'),'android','not a locale'));
insert into pu_out values('reg1',public.register_push_device(pg_temp.tok('U1a'),'android','az'));
insert into pu_out values('reg2',public.register_push_device(pg_temp.tok('U1b'),'android','az-AZ'));
insert into pu_out values('prefs_default',public.get_push_prefs());
reset role;
select is((select j->>'error' from pu_out where label='bad_token'),'push_token_invalid','short token refused');
select is((select j->>'error' from pu_out where label='bad_platform'),'push_platform_invalid','unknown platform refused');
select is((select j->>'error' from pu_out where label='bad_locale'),'push_locale_invalid','bad locale refused');
select is((select j->>'registered' from pu_out where label='reg1'),'true','device registered');
select is((select count(*) from public.push_devices where user_id=(select id from pu_users where label='U1')),2::bigint,'two devices for U1');
select is((select j from pu_out where label='prefs_default'),'{"daily": true, "friends": true, "tournaments": true}'::jsonb,'preferences default on');
insert into public.push_devices(token,user_id,platform) select pg_temp.tok(label),id,'android' from pu_users where label in('U2','U3','S','T1','D1','D2','D3');

-- RLS: a player sees only their own devices.
select set_config('request.jwt.claim.sub',(select id::text from pu_users where label='U2'),true);
set local role authenticated;
insert into pu_out values('u2_sees',jsonb_build_object('n',(select count(*) from public.push_devices)));
reset role;
select is((select j->>'n' from pu_out where label='u2_sees'),'1','player sees only own device');

-- Enqueue rules at Baku noon
create temporary table pu_enq(label text primary key,r text);
insert into pu_enq values
 ('t1',dominonline_private.enqueue_push((select id from pu_users where label='U1'),'tournament_start','T','B','tournament:x','k:t1',(select t from pu_time where label='noon')+interval '1 hour','{}',(select t from pu_time where label='noon'))),
 ('t1_again',dominonline_private.enqueue_push((select id from pu_users where label='U1'),'tournament_start','T','B','tournament:x','k:t1',(select t from pu_time where label='noon')+interval '1 hour','{}',(select t from pu_time where label='noon'))),
 ('d1',dominonline_private.enqueue_push((select id from pu_users where label='U1'),'daily_reminder','T','B','daily','k:d1',(select t from pu_time where label='noon')+interval '1 hour','{}',(select t from pu_time where label='noon'))),
 ('t3',dominonline_private.enqueue_push((select id from pu_users where label='U1'),'tournament_start','T','B','tournament:y','k:t3',(select t from pu_time where label='noon')+interval '1 hour','{}',(select t from pu_time where label='noon')));
insert into pu_enq select 'inv'||g,dominonline_private.enqueue_push((select id from pu_users where label='U1'),'friend_invite','T','B','room:ABCDEF','k:inv'||g,(select t from pu_time where label='noon')+interval '10 minute','{}',(select t from pu_time where label='noon')+g*interval '1 second') from generate_series(1,6) g;
select is((select r from pu_enq where label='t1'),'queued','first notice queued');
select is((select r from pu_enq where label='t1_again'),'duplicate','same dedupe key is not queued twice');
select is((select r from pu_enq where label='d1'),'queued','second notice of the day queued');
select is((select r from pu_enq where label='t3'),'daily_limit','third non-invite notice of the day is suppressed');
select is((select count(*) from pu_enq where label like 'inv%' and r='queued'),5::bigint,'five invites per hour pass');
select is((select r from pu_enq where label='inv6'),'hourly_limit','sixth invite in an hour is suppressed');
select is((select count(*) from dominonline_private.push_outbox o join dominonline_private.push_notices n on n.id=o.notice_id
 where n.user_id=(select id from pu_users where label='U1') and n.dedupe_key='k:t1'),2::bigint,'one outbox row per device');
select is((select count(*) from dominonline_private.push_outbox where user_id=(select id from pu_users where label='U1')
 and notice_id in(select id from dominonline_private.push_notices where status='suppressed')),0::bigint,'suppressed notices create no outbox rows');
select is((select data from dominonline_private.push_outbox where user_id=(select id from pu_users where label='U1') and kind='tournament_start' limit 1),
 '{"kind": "tournament_start", "target": "tournament:x"}'::jsonb,'FCM data carries kind and target');

-- Quiet hours 23:00-09:00 Baku
insert into pu_enq values
 ('late',dominonline_private.enqueue_push((select id from pu_users where label='U2'),'friend_invite','T','B','room:ABCDEF','k:late',(select t from pu_time where label='late')+interval '10 minute','{}',(select t from pu_time where label='late'))),
 ('early',dominonline_private.enqueue_push((select id from pu_users where label='U2'),'tournament_start','T','B','tournament:z','k:early',(select t from pu_time where label='early')+interval '1 hour','{}',(select t from pu_time where label='early'))),
 ('nine',dominonline_private.enqueue_push((select id from pu_users where label='U2'),'tournament_start','T','B','tournament:w','k:nine',(select t from pu_time where label='nine')+interval '1 hour','{}',(select t from pu_time where label='nine')));
select is((select r from pu_enq where label='late'),'queued','friend invites are not held back at 23:30 Baku (20261129140000)');
select is((select r from pu_enq where label='early'),'quiet_hours','08:59 Baku is quiet');
select is((select r from pu_enq where label='nine'),'queued','09:00 Baku is not quiet');

-- Preferences off, no device, expired
select set_config('request.jwt.claim.sub',(select id::text from pu_users where label='U3'),true);
set local role authenticated;
insert into pu_out values('u3_prefs',public.set_push_prefs(true,false,true));
reset role;
insert into pu_enq values
 ('pref_off',dominonline_private.enqueue_push((select id from pu_users where label='U3'),'tournament_start','T','B','tournament:x','k:p',(select t from pu_time where label='noon')+interval '1 hour','{}',(select t from pu_time where label='noon'))),
 ('pref_on',dominonline_private.enqueue_push((select id from pu_users where label='U3'),'daily_reminder','T','B','daily','k:p2',(select t from pu_time where label='noon')+interval '1 hour','{}',(select t from pu_time where label='noon'))),
 ('no_device',dominonline_private.enqueue_push((select id from pu_users where label='U4'),'daily_reminder','T','B','daily','k:n',(select t from pu_time where label='noon')+interval '1 hour','{}',(select t from pu_time where label='noon'))),
 ('expired',dominonline_private.enqueue_push((select id from pu_users where label='U2'),'daily_reminder','T','B','daily','k:e',(select t from pu_time where label='noon'),'{}',(select t from pu_time where label='noon')));
select is((select j->>'tournaments' from pu_out where label='u3_prefs'),'false','preference saved');
select is((select r from pu_enq where label='pref_off'),'pref_off','switched-off kind is not sent');
select is((select r from pu_enq where label='pref_on'),'queued','other kinds still sent');
select is((select r from pu_enq where label='no_device'),'no_device','player without a device gets nothing');
select is((select r from pu_enq where label='expired'),'expired','already expired notice is dropped');

-- Claim and complete (service role), at Baku noon + 1 minute
-- claim_push_batch_at is private (the Worker uses claim_push_batch); called here as owner.
insert into pu_out values('claim1',dominonline_private.claim_push_batch_at(100,(select t from pu_time where label='noon')+interval '1 minute'));
insert into pu_out values('claim2',dominonline_private.claim_push_batch_at(100,(select t from pu_time where label='noon')+interval '2 minute'));
insert into pu_out values('quiet_claim',dominonline_private.claim_push_batch_at(100,(select t from pu_time where label='early')));
select ok((select jsonb_array_length(j)>=9 from pu_out where label='claim1'),'claim leases pending rows');
select ok((select bool_and(x ? 'id' and x ? 'token' and x ? 'platform' and x ? 'kind' and x ? 'title' and x ? 'body' and x ? 'data')
 from pu_out, jsonb_array_elements(j) x where label='claim1'),'claimed rows have the contract fields');
select is((select jsonb_array_length(j) from pu_out where label='claim2'),0,'a second claim does not return leased rows');
select is((select j from pu_out where label='quiet_claim'),'[]'::jsonb,'nothing is sent during quiet hours (08:59 Baku)');

create temporary table pu_ids(label text primary key,id uuid,token text);
insert into pu_ids select 'sent',(x->>'id')::uuid,x->>'token' from pu_out,jsonb_array_elements(j) x where label='claim1' and x->>'token'=pg_temp.tok('U1a') and x->>'kind'='tournament_start';
insert into pu_ids select 'invalid',(x->>'id')::uuid,x->>'token' from pu_out,jsonb_array_elements(j) x where label='claim1' and x->>'token'=pg_temp.tok('U1b') and x->>'kind'='tournament_start';
insert into pu_ids select 'retry',(x->>'id')::uuid,x->>'token' from pu_out,jsonb_array_elements(j) x where label='claim1' and x->>'token'=pg_temp.tok('U1a') and x->>'kind'='friend_invite' order by x->>'id' limit 1;
grant select on pu_ids to service_role;
set local role service_role;
insert into pu_out values('complete',public.complete_push_batch(jsonb_build_array(
 jsonb_build_object('id',(select id from pu_ids where label='sent'),'result','sent'),
 jsonb_build_object('id',(select id from pu_ids where label='invalid'),'result','invalid_token'),
 jsonb_build_object('id',(select id from pu_ids where label='retry'),'result','retry'),
 jsonb_build_object('id',gen_random_uuid(),'result','sent'),
 jsonb_build_object('id',(select id from pu_ids where label='sent'),'result','bogus'))));
insert into pu_out values('complete_replay',public.complete_push_batch(jsonb_build_array(
 jsonb_build_object('id',(select id from pu_ids where label='sent'),'result','retry'))));
insert into pu_out values('bad_results',public.complete_push_batch('{"id":1}'::jsonb));
reset role;
select is((select j from pu_out where label='complete'),'{"sent": 1, "retry": 1, "failed": 0, "ignored": 2, "invalid_token": 1}'::jsonb,'complete counts each result');
select is((select status from dominonline_private.push_outbox where id=(select id from pu_ids where label='sent')),'sent','sent row is final');
select is((select j->>'ignored' from pu_out where label='complete_replay'),'1','completing a finished row changes nothing');
select is((select status from dominonline_private.push_outbox where id=(select id from pu_ids where label='sent')),'sent','replay keeps sent');
select ok(not exists(select 1 from public.push_devices where token=pg_temp.tok('U1b')),'invalid token deletes the device');
select ok((select bool_and(status in('failed','sent')) from dominonline_private.push_outbox where token=pg_temp.tok('U1b')),'other rows for an invalid token stop');
select is((select status from dominonline_private.push_outbox where id=(select id from pu_ids where label='retry')),'pending','retry returns the row to the queue');
select is((select j->>'error' from pu_out where label='bad_results'),'push_results_invalid','non-array results refused');

-- An abandoned lease is claimable again after 5 minutes.
insert into pu_out values('claim3',dominonline_private.claim_push_batch_at(100,(select t from pu_time where label='noon')+interval '8 minute'));
select ok((select count(*)>0 from pu_out,jsonb_array_elements(j) x where label='claim3' and x->>'token'=pg_temp.tok('U1a') and x->>'kind'='daily_reminder'),'expired lease is leased again');
select ok((select attempts=2 from dominonline_private.push_outbox where token=pg_temp.tok('U1a') and kind='daily_reminder'),'attempts are counted');

-- Producers: tournament starting within 10 minutes
insert into public.tournaments(tournament_key,name,status,format,team_mode,registration_start,registration_end,start_at,max_participants)
values('qa_push_soon','Push QA kuboku','registration_closed','single_elimination','team_2v2',(select t from pu_time where label='noon')-interval '2 day',(select t from pu_time where label='noon')-interval '1 day',(select t from pu_time where label='noon')+interval '8 minute',4),
      ('qa_push_later','Push QA later','registration_closed','single_elimination','team_2v2',(select t from pu_time where label='noon')-interval '2 day',(select t from pu_time where label='noon')-interval '1 day',(select t from pu_time where label='noon')+interval '40 minute',4);
insert into public.tournament_participants(tournament_id,user_id,registration_status)
select t.id,(select id from pu_users where label='T1'),'registered' from public.tournaments t where t.tournament_key in('qa_push_soon','qa_push_later');
insert into pu_out values('tour1',to_jsonb(dominonline_private.run_tournament_start_pushes((select t from pu_time where label='noon'))));
insert into pu_out values('tour2',to_jsonb(dominonline_private.run_tournament_start_pushes((select t from pu_time where label='noon')+interval '1 minute')));
select is((select j from pu_out where label='tour1'),'1'::jsonb,'one reminder for the tournament starting in 8 minutes');
select is((select j from pu_out where label='tour2'),'0'::jsonb,'the next minute does not repeat it');
select is((select body from dominonline_private.push_outbox where user_id=(select id from pu_users where label='T1') and kind='tournament_start'),
 '"Push QA kuboku" turniri 8 dəqiqəyə başlayır.','tournament text');
select is((select data->>'target' from dominonline_private.push_outbox where user_id=(select id from pu_users where label='T1') and kind='tournament_start'),
 'tournament:'||(select id::text from public.tournaments where tournament_key='qa_push_soon'),'tournament target');

-- Producers: daily reminder (claimed in the last 7 days, not today)
insert into dominonline_private.daily_reward_claims(user_id,reward_day,streak_day,coins) values
 ((select id from pu_users where label='D1'),dominonline_private.baku_today()-1,1,20),
 ((select id from pu_users where label='D2'),dominonline_private.baku_today()-1,1,20),
 ((select id from pu_users where label='D2'),dominonline_private.baku_today(),2,30),
 ((select id from pu_users where label='D3'),dominonline_private.baku_today()-10,1,20);
insert into pu_out values('daily',to_jsonb(dominonline_private.run_daily_push_reminders((select t from pu_time where label='noon')+interval '7 hour')));
select is((select j from pu_out where label='daily'),'1'::jsonb,'only the recent player who has not claimed today is reminded');
select ok(exists(select 1 from dominonline_private.push_outbox where user_id=(select id from pu_users where label='D1') and kind='daily_reminder' and data->>'target'='daily'),'daily reminder for D1');

-- Producer: friend invite trigger (decided by the current Baku hour)
insert into dominonline_private.friend_rooms(owner_id,name,code,password_hash,host,port,encryption_reference,encryption_key,status,expires_at)
values((select id from pu_users where label='S'),'Push room','PUSH23','x','127.0.0.1',7777,repeat('a',32),decode(repeat('ab',32),'hex'),'open',clock_timestamp()+interval '1 hour');
insert into public.room_invites(from_user,to_user,room_id,room_code)
values((select id from pu_users where label='S'),(select id from pu_users where label='U3'),(select id from dominonline_private.friend_rooms where code='PUSH23'),'PUSH23');
select is((select status from dominonline_private.push_notices where user_id=(select id from pu_users where label='U3') and kind='friend_invite'),
 case when extract(hour from clock_timestamp() at time zone 'Asia/Baku') >= 23 or extract(hour from clock_timestamp() at time zone 'Asia/Baku') < 9
      then 'suppressed' else 'queued' end,'room invite enqueues a friend_invite notice');
select ok((select count(*)=1 from public.room_invites where room_code='PUSH23'),'the invite itself is saved');
select ok(coalesce((select data->>'target'='room:PUSH23' and data ? 'invite_id' and body='Push S səni masaya dəvət edir.'
 from dominonline_private.push_outbox where user_id=(select id from pu_users where label='U3') and kind='friend_invite'),true),'invite text and target');

-- Unregister
select set_config('request.jwt.claim.sub',(select id::text from pu_users where label='U1'),true);
set local role authenticated;
insert into pu_out values('unreg',public.unregister_push_device(pg_temp.tok('U1a')));
insert into pu_out values('unreg_other',public.unregister_push_device(pg_temp.tok('U2')));
reset role;
select is((select j->>'unregistered' from pu_out where label='unreg'),'true','own device unregistered');
select is((select j->>'unregistered' from pu_out where label='unreg_other'),'false','another player''s device cannot be unregistered');
select ok(exists(select 1 from public.push_devices where token=pg_temp.tok('U2')),'other device kept');

select * from finish();
rollback;
