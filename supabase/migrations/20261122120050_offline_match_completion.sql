-- Offline (vs computer) match completion, decided 2026-11-22 by the main session for the user.
-- Before this, nothing on the server could prove an offline match, so vs_computer rewards were
-- never registered. Now:
--   begin_offline_match()  -> server match id + server start time; one open match per player
--                             (a new one cancels the previous open one).
--   finish_offline_match(match, won) -> owner only, once (replays return the same answer).
--     * at least 3 minutes after begin, at most 2 hours;
--     * the first 15 finished matches of a Baku day register a vs_computer reward event
--       (10 coins + 5 XP via the existing claim_my_match_reward flow);
--     * later matches that day are still recorded and count toward achievements and daily
--       tasks, but pay nothing.
-- The win flag is the client's word; it only feeds achievement and task requirements, never coins.
-- Offline matches never count toward the gift_cosmetic new-sender gate (online play only).
begin;

create table dominonline_private.offline_matches (
    id uuid primary key default gen_random_uuid(),
    user_id uuid not null references public.profiles(id) on delete cascade,
    status text not null default 'open' check (status in ('open', 'finished', 'cancelled', 'expired')),
    started_at timestamptz not null default clock_timestamp(),
    finished_at timestamptz,
    won boolean,
    rewarded boolean not null default false,
    reward_event_id uuid references public.match_reward_events(id) on delete set null,
    check ((status = 'finished') = (finished_at is not null and won is not null)),
    check (not rewarded or status = 'finished')
);
create unique index offline_matches_one_open on dominonline_private.offline_matches(user_id) where status = 'open';
create index offline_matches_user_finished on dominonline_private.offline_matches(user_id, finished_at) where status = 'finished';
alter table dominonline_private.offline_matches enable row level security;
revoke all on dominonline_private.offline_matches from public, anon, authenticated, service_role;

create function public.begin_offline_match()
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.daily_caller();
    created dominonline_private.offline_matches;
begin
    if caller is null then return jsonb_build_object('error', 'offline_auth_required'); end if;
    perform 1 from public.profiles p where p.id = caller for update;
    update dominonline_private.offline_matches m set status = 'cancelled'
    where m.user_id = caller and m.status = 'open';
    insert into dominonline_private.offline_matches(user_id) values (caller) returning * into created;
    return jsonb_build_object('match_id', created.id, 'started_at', created.started_at);
end;
$$;

create function public.finish_offline_match(p_match uuid, p_won boolean)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.daily_caller();
    m dominonline_private.offline_matches;
    finished_now timestamptz;
    day_start timestamptz;
    paid_today integer;
    event_id uuid;
begin
    if caller is null then return jsonb_build_object('error', 'offline_auth_required'); end if;
    if p_match is null or p_won is null then return jsonb_build_object('error', 'offline_match_invalid'); end if;
    -- Lock order: profile, then match (begin_offline_match and apply_coins lock the profile too).
    perform 1 from public.profiles p where p.id = caller for update;
    select * into m from dominonline_private.offline_matches x where x.id = p_match for update;
    if m.id is null or m.user_id <> caller then return jsonb_build_object('error', 'offline_match_not_found'); end if;
    if m.status = 'finished' then
        return jsonb_build_object('finished', true, 'duplicate', true, 'match_id', m.id, 'won', m.won,
            'rewarded', m.rewarded, 'reward_event_id', m.reward_event_id);
    end if;
    if m.status = 'cancelled' then return jsonb_build_object('error', 'offline_match_cancelled'); end if;
    finished_now := clock_timestamp();
    if m.status = 'expired' or finished_now - m.started_at > interval '2 hours' then
        update dominonline_private.offline_matches x set status = 'expired' where x.id = m.id;
        return jsonb_build_object('error', 'offline_match_expired');
    end if;
    if finished_now - m.started_at < interval '3 minutes' then
        return jsonb_build_object('error', 'offline_match_too_short',
            'seconds_left', ceil(extract(epoch from (m.started_at + interval '3 minutes' - finished_now)))::integer);
    end if;
    day_start := dominonline_private.baku_today()::timestamp at time zone 'Asia/Baku';
    select count(*) into paid_today from dominonline_private.offline_matches x
    where x.user_id = caller and x.rewarded and x.finished_at >= day_start;
    if paid_today < 15 then
        event_id := dominonline_private.register_match_reward(caller, m.id, 'vs_computer', 'vs_computer_complete');
    end if;
    update dominonline_private.offline_matches x
    set status = 'finished', finished_at = finished_now, won = p_won,
        rewarded = event_id is not null, reward_event_id = event_id
    where x.id = m.id;
    return jsonb_build_object('finished', true, 'duplicate', false, 'match_id', m.id, 'won', p_won,
        'rewarded', event_id is not null, 'reward_event_id', event_id,
        'paid_today', paid_today + case when event_id is null then 0 else 1 end, 'daily_paid_limit', 15);
end;
$$;

revoke all on function public.begin_offline_match(), public.finish_offline_match(uuid, boolean)
    from public, anon, authenticated, service_role;
grant execute on function public.begin_offline_match(), public.finish_offline_match(uuid, boolean) to authenticated;
notify pgrst, 'reload schema';
commit;
