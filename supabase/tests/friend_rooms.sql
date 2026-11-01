-- Hosted rollback-only contract check. Requires the existing dost1/dost2
-- test accounts and the friend-room migration. No Auth/profile writes.
-- Run as the migration administrator; all directory changes are rolled back.
begin;
do $checks$
#variable_conflict use_variable
declare
    host_id uuid;
    friend_id uuid;
    created jsonb;
    joined jsonb;
    response jsonb;
    room_id uuid;
    room_code text;
    role_name text;
    table_name text;
    signature text;
    i integer;
begin
    select u.id into host_id from auth.users u where lower(u.email) = 'dominonline.dost1@example.com';
    select u.id into friend_id from auth.users u where lower(u.email) = 'dominonline.dost2@example.com';
    if host_id is null or friend_id is null then
        raise exception 'friend_room_test_accounts_missing';
    end if;
    foreach table_name in array array['dominonline_private.friend_rooms', 'dominonline_private.friend_room_join_attempts'] loop
        if not (select c.relrowsecurity from pg_class c where c.oid = table_name::regclass) then
            raise exception 'friend_room_test_rls_missing';
        end if;
        foreach role_name in array array['anon', 'authenticated', 'service_role'] loop
            if has_table_privilege(role_name, table_name, 'SELECT,INSERT,UPDATE,DELETE,TRUNCATE,REFERENCES,TRIGGER') then
                raise exception 'friend_room_test_table_grant_leak';
            end if;
        end loop;
    end loop;
    foreach signature in array array[
        'public.create_friend_room(text,text,text,integer,text,text)', 'public.list_friend_rooms(text)',
        'public.join_friend_room(text,text)', 'public.update_friend_room(uuid,integer,text)', 'public.close_friend_room(uuid)'
    ] loop
        if has_function_privilege('anon', signature, 'EXECUTE')
           or has_function_privilege('service_role', signature, 'EXECUTE')
           or not has_function_privilege('authenticated', signature, 'EXECUTE') then
            raise exception 'friend_room_test_rpc_grant_invalid';
        end if;
    end loop;

    perform set_config('request.jwt.claim.sub', host_id::text, true);
    created := public.create_friend_room('Rollback friend-room probe', '1234', '192.168.1.5', 7777, repeat('a',32), repeat('b',64));
    if created ? 'error' or created ? 'encryption_key' or created ? 'host' or created ? 'password_hash' then
        raise exception 'friend_room_test_create_failed';
    end if;
    room_id := (created->>'id')::uuid;
    room_code := created->>'code';
    if not exists(select 1 from dominonline_private.friend_rooms r where r.id=room_id and r.status='starting'
                  and extensions.crypt('1234',r.password_hash)=r.password_hash and octet_length(r.encryption_key)=32) then
        raise exception 'friend_room_test_secret_storage_failed';
    end if;

    perform set_config('request.jwt.claim.sub', friend_id::text, true);
    if exists(select 1 from jsonb_array_elements(public.list_friend_rooms(room_code)->'rooms') s where s->>'id'=room_id::text)
       or public.join_friend_room(room_code,'1234')->>'error' is distinct from 'friend_room_unavailable'
       or public.update_friend_room(room_id,1,'open')->>'error' is distinct from 'friend_room_owner_required'
       or public.close_friend_room(room_id)->>'error' is distinct from 'friend_room_owner_required' then
        raise exception 'friend_room_test_startup_or_ownership_failed';
    end if;
    perform set_config('request.jwt.claim.sub', host_id::text, true);
    if public.update_friend_room(room_id,1,'open')->>'status' is distinct from 'open' then
        raise exception 'friend_room_test_open_failed';
    end if;
    perform set_config('request.jwt.claim.sub', friend_id::text, true);
    select s into response from jsonb_array_elements(public.list_friend_rooms(lower(room_code))->'rooms') s where s->>'id'=room_id::text;
    if response is null or response ? 'host' or response ? 'port' or response ? 'encryption_reference'
       or response ? 'encryption_key' or response ? 'password_hash' or response ? 'owner_id'
       or response->>'player_count' is distinct from '1' or response->>'host_display_name' is null then
        raise exception 'friend_room_test_summary_failed';
    end if;

    for i in 1..5 loop
        if public.join_friend_room(room_code,'wrong')->>'error' is distinct from 'friend_room_wrong_password' then
            raise exception 'friend_room_test_wrong_password_failed';
        end if;
    end loop;
    if public.join_friend_room(room_code,'1234')->>'error' is distinct from 'friend_room_rate_limited'
       or not exists(select 1 from dominonline_private.friend_room_join_attempts a where a.room_id=room_id and a.user_id=friend_id and a.failures=5) then
        raise exception 'friend_room_test_throttle_failed';
    end if;
    update dominonline_private.friend_room_join_attempts a
       set window_started_at=clock_timestamp()-interval '61 seconds',blocked_until=clock_timestamp()-interval '1 second'
     where a.room_id=room_id and a.user_id=friend_id;
    joined := public.join_friend_room(lower(room_code),'1234');
    if joined->>'encryption_key' is distinct from repeat('b',64)
       or joined->>'encryption_reference' is distinct from repeat('a',32)
       or joined->>'host' is distinct from '192.168.1.5' or joined ? 'password_hash' then
        raise exception 'friend_room_test_join_failed';
    end if;

    perform set_config('request.jwt.claim.sub', host_id::text, true);
    perform public.update_friend_room(room_id,4,'open');
    perform set_config('request.jwt.claim.sub', friend_id::text, true);
    if public.join_friend_room(room_code,'1234')->>'error' is distinct from 'friend_room_full' then
        raise exception 'friend_room_test_full_failed';
    end if;
    perform set_config('request.jwt.claim.sub', host_id::text, true);
    perform public.update_friend_room(room_id,4,'playing');
    perform set_config('request.jwt.claim.sub', friend_id::text, true);
    if public.join_friend_room(room_code,'1234')->>'error' is distinct from 'friend_room_playing' then
        raise exception 'friend_room_test_playing_failed';
    end if;
    perform set_config('request.jwt.claim.sub', host_id::text, true);
    perform public.close_friend_room(room_id);
    if exists(select 1 from dominonline_private.friend_rooms r where r.id=room_id)
       or exists(select 1 from dominonline_private.friend_room_join_attempts a where a.room_id=room_id)
       or (public.close_friend_room(room_id)->>'closed')::boolean is distinct from true then
        raise exception 'friend_room_test_close_failed';
    end if;
end;
$checks$;
select 'PASS: hosted friend-room privileges, startup, ownership, secret-safe listing, password throttling, full/playing admission and closure' as result;
rollback;
