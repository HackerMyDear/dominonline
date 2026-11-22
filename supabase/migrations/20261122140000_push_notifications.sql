-- Wave 4 / O8: push notifications backend (contract B in Docs/Audit-2026-11-22/WAVE4_TASKS.md).
--
-- Client RPCs (authenticated):
--   register_push_device(p_token text, p_platform text, p_locale text) -> {registered}
--   unregister_push_device(p_token text)                               -> {unregistered}
--   set_push_prefs(p_friends bool, p_tournaments bool, p_daily bool)   -> {friends, tournaments, daily}
--   get_push_prefs()                                                   -> same (extra, read-only)
-- Worker RPCs (service_role only; public wrappers because PostgREST exposes only `public`):
--   claim_push_batch(p_limit int) -> [{id, token, platform, kind, title, body, data}]
--   complete_push_batch(p_results jsonb [{id, result: sent|invalid_token|retry}]) -> counts
--
-- Kinds and producers:
--   friend_invite    trigger on public.room_invites (send_room_invite); target "room:<room code>"
--   tournament_start pg_cron every minute: registered tournament starts within 10 minutes;
--                    target "tournament:<id>". (The tournament tick function itself is not
--                    changed: it is already pushed, and a separate job keeps the two independent.)
--   daily_reminder   pg_cron 15:00 UTC = 19:00 Baku: claimed a daily bonus in the last 7 days
--                    but not today; target "daily".
-- Rules, decided at enqueue time and recorded on the notice:
--   * the player's preference for the kind (default on);
--   * at least one registered device;
--   * quiet hours 23:00-09:00 Baku: suppressed, not delayed (all three kinds are stale by 09:00);
--   * at most 2 non-invite notices per Baku day; friend_invite at most 5 per hour;
--   * one notice per dedupe key (invite id, tournament id, Baku day).
-- Delivery: one outbox row per device. A claim leases rows for 5 minutes; an unanswered lease is
-- claimable again; after 5 attempts a row fails. invalid_token deletes the device.
begin;

create table public.push_devices (
    token text primary key check (char_length(token) between 20 and 4096),
    user_id uuid not null references public.profiles(id) on delete cascade,
    platform text not null check (platform in ('android', 'ios')),
    locale text check (locale is null or locale ~ '^[A-Za-z]{2,3}([-_][A-Za-z0-9]{2,8})?$'),
    created_at timestamptz not null default now(),
    updated_at timestamptz not null default now()
);
create index push_devices_user_idx on public.push_devices(user_id, updated_at desc);

create table public.push_prefs (
    user_id uuid primary key references public.profiles(id) on delete cascade,
    friends boolean not null default true,
    tournaments boolean not null default true,
    daily boolean not null default true,
    updated_at timestamptz not null default now()
);

create table dominonline_private.push_notices (
    id uuid primary key default gen_random_uuid(),
    user_id uuid not null references public.profiles(id) on delete cascade,
    kind text not null check (kind in ('friend_invite', 'tournament_start', 'daily_reminder')),
    dedupe_key text not null check (char_length(dedupe_key) between 1 and 128),
    status text not null check (status in ('queued', 'suppressed')),
    reason text check (reason is null or reason in ('quiet_hours', 'daily_limit', 'hourly_limit')),
    created_at timestamptz not null default clock_timestamp(),
    unique (user_id, dedupe_key),
    check ((status = 'suppressed') = (reason is not null))
);
create index push_notices_user_kind_time on dominonline_private.push_notices(user_id, kind, created_at);

create table dominonline_private.push_outbox (
    id uuid primary key default gen_random_uuid(),
    notice_id uuid not null references dominonline_private.push_notices(id) on delete cascade,
    user_id uuid not null references public.profiles(id) on delete cascade,
    token text not null,
    platform text not null,
    kind text not null,
    title text not null check (char_length(title) between 1 and 100),
    body text not null check (char_length(body) between 1 and 300),
    data jsonb not null check (jsonb_typeof(data) = 'object'),
    status text not null default 'pending' check (status in ('pending', 'claimed', 'sent', 'failed', 'expired')),
    attempts integer not null default 0 check (attempts between 0 and 5),
    created_at timestamptz not null default clock_timestamp(),
    expires_at timestamptz not null,
    claimed_at timestamptz,
    completed_at timestamptz,
    last_result text,
    unique (notice_id, token)
);
create index push_outbox_pending on dominonline_private.push_outbox(created_at) where status in ('pending', 'claimed');

alter table public.push_devices enable row level security;
alter table public.push_prefs enable row level security;
alter table dominonline_private.push_notices enable row level security;
alter table dominonline_private.push_outbox enable row level security;
revoke all on public.push_devices, public.push_prefs, dominonline_private.push_notices, dominonline_private.push_outbox
    from public, anon, authenticated, service_role;
-- Players see their own devices and preferences; tokens of other players are never visible.
grant select on public.push_devices, public.push_prefs to authenticated;
create policy push_devices_own on public.push_devices for select to authenticated using (user_id = (select auth.uid()));
create policy push_prefs_own on public.push_prefs for select to authenticated using (user_id = (select auth.uid()));

-- Client RPCs ------------------------------------------------------------------------------------

create function public.register_push_device(p_token text, p_platform text, p_locale text)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.daily_caller();
    clean_token text := btrim(coalesce(p_token, ''));
    clean_locale text := nullif(btrim(coalesce(p_locale, '')), '');
begin
    if caller is null then return jsonb_build_object('error', 'push_auth_required'); end if;
    if char_length(clean_token) not between 20 and 4096 or clean_token ~ '\s' then
        return jsonb_build_object('error', 'push_token_invalid');
    end if;
    if p_platform is null or p_platform not in ('android', 'ios') then
        return jsonb_build_object('error', 'push_platform_invalid');
    end if;
    if clean_locale is not null and clean_locale !~ '^[A-Za-z]{2,3}([-_][A-Za-z0-9]{2,8})?$' then
        return jsonb_build_object('error', 'push_locale_invalid');
    end if;
    perform 1 from public.profiles p where p.id = caller for update;
    -- A token belongs to one device; signing in with another account moves it.
    insert into public.push_devices(token, user_id, platform, locale)
    values (clean_token, caller, p_platform, clean_locale)
    on conflict (token) do update set user_id = excluded.user_id, platform = excluded.platform,
        locale = excluded.locale, updated_at = now();
    -- Keep the 10 most recently registered devices per player.
    delete from public.push_devices d where d.user_id = caller and d.token not in (
        select x.token from public.push_devices x where x.user_id = caller order by x.updated_at desc, x.token limit 10);
    return jsonb_build_object('registered', true);
end;
$$;

create function public.unregister_push_device(p_token text)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.daily_caller();
    removed integer;
begin
    if caller is null then return jsonb_build_object('error', 'push_auth_required'); end if;
    delete from public.push_devices d where d.token = btrim(coalesce(p_token, '')) and d.user_id = caller;
    get diagnostics removed = row_count;
    return jsonb_build_object('unregistered', removed > 0);
end;
$$;

create function public.set_push_prefs(p_friends boolean, p_tournaments boolean, p_daily boolean)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.daily_caller();
    saved public.push_prefs;
begin
    if caller is null then return jsonb_build_object('error', 'push_auth_required'); end if;
    if p_friends is null or p_tournaments is null or p_daily is null then
        return jsonb_build_object('error', 'push_prefs_invalid');
    end if;
    insert into public.push_prefs(user_id, friends, tournaments, daily)
    values (caller, p_friends, p_tournaments, p_daily)
    on conflict (user_id) do update set friends = excluded.friends, tournaments = excluded.tournaments,
        daily = excluded.daily, updated_at = now()
    returning * into saved;
    return jsonb_build_object('friends', saved.friends, 'tournaments', saved.tournaments, 'daily', saved.daily);
end;
$$;

create function public.get_push_prefs()
returns jsonb language plpgsql stable security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.daily_caller();
    saved public.push_prefs;
begin
    if caller is null then return jsonb_build_object('error', 'push_auth_required'); end if;
    select * into saved from public.push_prefs p where p.user_id = caller;
    return jsonb_build_object('friends', coalesce(saved.friends, true), 'tournaments', coalesce(saved.tournaments, true),
        'daily', coalesce(saved.daily, true));
end;
$$;

-- Enqueue ------------------------------------------------------------------------------------------

-- Returns what happened: queued | duplicate | pref_off | no_device | expired | quiet_hours |
-- daily_limit | hourly_limit. Suppressed notices are recorded so the dedupe key stays used.
create function dominonline_private.enqueue_push(p_user uuid, p_kind text, p_title text, p_body text,
    p_target text, p_dedupe text, p_expires_at timestamptz, p_extra jsonb default '{}'::jsonb,
    p_now timestamptz default clock_timestamp())
returns text language plpgsql security definer set search_path = '' as $$
declare
    prefs public.push_prefs;
    allowed boolean;
    baku_local timestamp := p_now at time zone 'Asia/Baku';
    day_start timestamptz := (baku_local::date)::timestamp at time zone 'Asia/Baku';
    blocked text;
    notice uuid;
begin
    if p_user is null or p_kind is null or p_expires_at is null or p_now >= p_expires_at then return 'expired'; end if;
    select * into prefs from public.push_prefs p where p.user_id = p_user;
    allowed := case p_kind when 'friend_invite' then coalesce(prefs.friends, true)
                           when 'tournament_start' then coalesce(prefs.tournaments, true)
                           when 'daily_reminder' then coalesce(prefs.daily, true) end;
    if not coalesce(allowed, false) then return 'pref_off'; end if;
    if not exists (select 1 from public.push_devices d where d.user_id = p_user) then return 'no_device'; end if;
    -- One player's notices are decided one at a time.
    perform 1 from public.profiles p where p.id = p_user for update;
    if exists (select 1 from dominonline_private.push_notices n where n.user_id = p_user and n.dedupe_key = p_dedupe) then
        return 'duplicate';
    end if;
    if extract(hour from baku_local) >= 23 or extract(hour from baku_local) < 9 then
        blocked := 'quiet_hours';
    elsif p_kind = 'friend_invite' then
        if (select count(*) from dominonline_private.push_notices n where n.user_id = p_user and n.status = 'queued'
            and n.kind = 'friend_invite' and n.created_at > p_now - interval '1 hour') >= 5 then
            blocked := 'hourly_limit';
        end if;
    elsif (select count(*) from dominonline_private.push_notices n where n.user_id = p_user and n.status = 'queued'
           and n.kind <> 'friend_invite' and n.created_at >= day_start) >= 2 then
        blocked := 'daily_limit';
    end if;
    insert into dominonline_private.push_notices(user_id, kind, dedupe_key, status, reason, created_at)
    values (p_user, p_kind, p_dedupe, case when blocked is null then 'queued' else 'suppressed' end, blocked, p_now)
    returning id into notice;
    if blocked is not null then return blocked; end if;
    insert into dominonline_private.push_outbox(notice_id, user_id, token, platform, kind, title, body, data, created_at, expires_at)
    select notice, p_user, d.token, d.platform, p_kind, p_title, p_body,
           jsonb_build_object('kind', p_kind, 'target', p_target) || coalesce(p_extra, '{}'::jsonb), p_now, p_expires_at
    from public.push_devices d where d.user_id = p_user;
    return 'queued';
end;
$$;

-- Producers ------------------------------------------------------------------------------------------

create function dominonline_private.push_on_room_invite() returns trigger
language plpgsql security definer set search_path = '' as $$
declare
    sender text;
begin
    select coalesce(nullif(p.display_name, ''), p.username) into sender from public.profiles p where p.id = new.from_user;
    -- A push problem must never block the invite itself.
    begin
        perform dominonline_private.enqueue_push(new.to_user, 'friend_invite', 'Masaya dəvət',
            left(coalesce(sender, 'Dostun') || ' səni masaya dəvət edir.', 300),
            'room:' || new.room_code, 'invite:' || new.id, new.expires_at, jsonb_build_object('invite_id', new.id));
    exception when others then
        raise warning 'push_on_room_invite: %', sqlerrm;
    end;
    return new;
end;
$$;
create trigger room_invites_push after insert on public.room_invites
    for each row execute function dominonline_private.push_on_room_invite();

create function dominonline_private.run_tournament_start_pushes(p_now timestamptz default clock_timestamp())
returns integer language plpgsql security definer set search_path = '' as $$
declare
    r record;
    queued integer := 0;
begin
    for r in
        select t.id, t.name, t.start_at, p.user_id
        from public.tournaments t
        join public.tournament_participants p on p.tournament_id = t.id
        where t.status in ('registration_open', 'registration_closed')
          and t.start_at > p_now and t.start_at <= p_now + interval '10 minutes'
          and p.registration_status in ('registered', 'checked_in', 'active')
        order by t.start_at, t.id, p.user_id
        limit 5000
    loop
        if dominonline_private.enqueue_push(r.user_id, 'tournament_start', 'Turnir başlayır',
            left(format('"%s" turniri %s dəqiqəyə başlayır.', r.name,
                greatest(1, ceil(extract(epoch from (r.start_at - p_now)) / 60)::integer)), 300),
            'tournament:' || r.id, 'tournament_start:' || r.id, r.start_at, '{}'::jsonb, p_now) = 'queued' then
            queued := queued + 1;
        end if;
    end loop;
    return queued;
end;
$$;

create function dominonline_private.run_daily_push_reminders(p_now timestamptz default clock_timestamp())
returns integer language plpgsql security definer set search_path = '' as $$
declare
    today date := (p_now at time zone 'Asia/Baku')::date;
    day_end timestamptz := (today::timestamp + interval '23 hours') at time zone 'Asia/Baku';
    r record;
    queued integer := 0;
begin
    for r in
        select distinct c.user_id from dominonline_private.daily_reward_claims c
        where c.reward_day between today - 7 and today - 1
          and not exists (select 1 from dominonline_private.daily_reward_claims x
                          where x.user_id = c.user_id and x.reward_day = today)
        limit 100000
    loop
        if dominonline_private.enqueue_push(r.user_id, 'daily_reminder', 'Gündəlik bonus',
            'Bugünkü bonusun səni gözləyir. Gün bitməmiş götür!', 'daily', 'daily:' || today::text,
            day_end, '{}'::jsonb, p_now) = 'queued' then
            queued := queued + 1;
        end if;
    end loop;
    return queued;
end;
$$;

-- Worker delivery -------------------------------------------------------------------------------------

-- p_now exists for tests; the Worker calls claim_push_batch(p_limit), which passes the clock.
create function dominonline_private.claim_push_batch_at(p_limit integer, p_now timestamptz)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    now_at timestamptz := coalesce(p_now, clock_timestamp());
    baku_hour double precision := extract(hour from now_at at time zone 'Asia/Baku');
    claimed jsonb;
begin
    update dominonline_private.push_outbox o set status = 'expired', completed_at = now_at
    where o.status in ('pending', 'claimed') and o.expires_at <= now_at;
    -- A lease nobody completed within 5 minutes is claimable again.
    update dominonline_private.push_outbox o set status = case when o.attempts >= 5 then 'failed' else 'pending' end,
        completed_at = case when o.attempts >= 5 then now_at end, last_result = 'lease_expired'
    where o.status = 'claimed' and o.claimed_at < now_at - interval '5 minutes';
    -- Rows whose device was unregistered since enqueue are dropped.
    update dominonline_private.push_outbox o set status = 'failed', completed_at = now_at, last_result = 'device_gone'
    where o.status = 'pending'
      and not exists (select 1 from public.push_devices d where d.token = o.token and d.user_id = o.user_id);
    if baku_hour >= 23 or baku_hour < 9 then return '[]'::jsonb; end if;
    with picked as (
        select o.id from dominonline_private.push_outbox o
        where o.status = 'pending'
        order by o.created_at, o.id
        limit least(greatest(coalesce(p_limit, 100), 1), 500)
        for update skip locked
    ), leased as (
        update dominonline_private.push_outbox o set status = 'claimed', claimed_at = now_at, attempts = o.attempts + 1
        from picked where o.id = picked.id
        returning o.*
    )
    select coalesce(jsonb_agg(jsonb_build_object('id', l.id, 'token', l.token, 'platform', l.platform, 'kind', l.kind,
        'title', l.title, 'body', l.body, 'data', l.data) order by l.created_at, l.id), '[]'::jsonb)
    into claimed from leased l;
    return claimed;
end;
$$;

create function dominonline_private.claim_push_batch(p_limit integer) returns jsonb
language sql security definer set search_path = '' as $$ select dominonline_private.claim_push_batch_at(p_limit, clock_timestamp()); $$;

create function dominonline_private.complete_push_batch(p_results jsonb)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    item jsonb;
    row_ dominonline_private.push_outbox;
    sent integer := 0; invalid integer := 0; retried integer := 0; failed integer := 0; ignored integer := 0;
begin
    if p_results is null or jsonb_typeof(p_results) <> 'array' or jsonb_array_length(p_results) > 1000 then
        return jsonb_build_object('error', 'push_results_invalid');
    end if;
    for item in select * from jsonb_array_elements(p_results) loop
        row_ := null;
        if jsonb_typeof(item) = 'object' and coalesce(item->>'id', '') ~* '^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$' then
            select * into row_ from dominonline_private.push_outbox o where o.id = (item->>'id')::uuid for update;
        end if;
        -- Only a live lease can be completed; replays and unknown ids change nothing.
        if row_.id is null or row_.status <> 'claimed'
           or coalesce(item->>'result', '') not in ('sent', 'invalid_token', 'retry') then
            ignored := ignored + 1;
            continue;
        end if;
        if item->>'result' = 'sent' then
            update dominonline_private.push_outbox o set status = 'sent', completed_at = clock_timestamp(), last_result = 'sent' where o.id = row_.id;
            sent := sent + 1;
        elsif item->>'result' = 'invalid_token' then
            update dominonline_private.push_outbox o set status = 'failed', completed_at = clock_timestamp(), last_result = 'invalid_token' where o.id = row_.id;
            delete from public.push_devices d where d.token = row_.token;
            update dominonline_private.push_outbox o set status = 'failed', completed_at = clock_timestamp(), last_result = 'invalid_token'
            where o.token = row_.token and o.status in ('pending', 'claimed');
            invalid := invalid + 1;
        elsif row_.attempts >= 5 then
            update dominonline_private.push_outbox o set status = 'failed', completed_at = clock_timestamp(), last_result = 'retry' where o.id = row_.id;
            failed := failed + 1;
        else
            update dominonline_private.push_outbox o set status = 'pending', claimed_at = null, last_result = 'retry' where o.id = row_.id;
            retried := retried + 1;
        end if;
    end loop;
    return jsonb_build_object('sent', sent, 'invalid_token', invalid, 'retry', retried, 'failed', failed, 'ignored', ignored);
end;
$$;

create function public.claim_push_batch(p_limit integer) returns jsonb
language sql security invoker set search_path = '' as $$ select dominonline_private.claim_push_batch(p_limit); $$;
create function public.complete_push_batch(p_results jsonb) returns jsonb
language sql security invoker set search_path = '' as $$ select dominonline_private.complete_push_batch(p_results); $$;

revoke all on function public.register_push_device(text, text, text), public.unregister_push_device(text),
    public.set_push_prefs(boolean, boolean, boolean), public.get_push_prefs(),
    dominonline_private.enqueue_push(uuid, text, text, text, text, text, timestamptz, jsonb, timestamptz),
    dominonline_private.push_on_room_invite(),
    dominonline_private.run_tournament_start_pushes(timestamptz), dominonline_private.run_daily_push_reminders(timestamptz),
    dominonline_private.claim_push_batch_at(integer, timestamptz),
    dominonline_private.claim_push_batch(integer), dominonline_private.complete_push_batch(jsonb),
    public.claim_push_batch(integer), public.complete_push_batch(jsonb)
    from public, anon, authenticated, service_role;
grant execute on function public.register_push_device(text, text, text), public.unregister_push_device(text),
    public.set_push_prefs(boolean, boolean, boolean), public.get_push_prefs() to authenticated;
grant execute on function dominonline_private.claim_push_batch(integer), dominonline_private.complete_push_batch(jsonb),
    public.claim_push_batch(integer), public.complete_push_batch(jsonb) to service_role;

-- Schedules: tournament reminders every minute; daily reminder at 19:00 Baku (UTC+4, no DST).
do $$
begin
    if exists (select 1 from pg_catalog.pg_available_extensions where name = 'pg_cron') then
        create extension if not exists pg_cron;
        perform cron.unschedule(jobid) from cron.job
        where jobname in ('dominonline-push-tournament-start', 'dominonline-push-daily');
        perform cron.schedule('dominonline-push-tournament-start', '* * * * *',
            'select dominonline_private.run_tournament_start_pushes();');
        perform cron.schedule('dominonline-push-daily', '0 15 * * *',
            'select dominonline_private.run_daily_push_reminders();');
    else
        raise notice 'pg_cron unavailable: push producers are not scheduled';
    end if;
end $$;

notify pgrst, 'reload schema';
commit;
