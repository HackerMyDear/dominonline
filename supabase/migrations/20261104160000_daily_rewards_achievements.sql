-- Daily bonus (seven-day ladder), three daily tasks and one-time achievement coins.
-- Days turn over at midnight Baku time. The daily bonus is decided by the server alone.
-- Task progress and achievement unlocks are reported by the client (accepted v1 risk):
-- a modified client can claim them early, but never more than the daily or one-time
-- amount an honest player reaches, because every claim is keyed and stored here.
begin;

create table public.daily_reward_ladder (
    streak_day integer primary key check (streak_day between 1 and 7),
    coins bigint not null check (coins between 1 and 10000)
);
insert into public.daily_reward_ladder(streak_day, coins) values
    (1, 20), (2, 30), (3, 40), (4, 50), (5, 60), (6, 80), (7, 150);

create table dominonline_private.daily_reward_claims (
    user_id uuid not null references public.profiles(id) on delete cascade,
    reward_day date not null,
    streak_day integer not null check (streak_day between 1 and 7),
    coins bigint not null check (coins > 0),
    claimed_at timestamptz not null default now(),
    primary key (user_id, reward_day)
);

-- The client maps each key to a counter in its play record; keep the keys in step with DominoDailyTasks.
create table public.daily_task_definitions (
    task_key text primary key check (task_key ~ '^[a-z0-9_]{3,40}$'),
    target integer not null check (target between 1 and 100),
    coins bigint not null check (coins between 1 and 1000),
    enabled boolean not null default true
);
insert into public.daily_task_definitions(task_key, target, coins) values
    ('play_matches', 2, 25), ('win_match', 1, 30), ('win_hands', 5, 25),
    ('close_hands', 2, 30), ('fish', 1, 40), ('play_online', 1, 30);

create table dominonline_private.daily_task_claims (
    user_id uuid not null references public.profiles(id) on delete cascade,
    task_day date not null,
    task_key text not null references public.daily_task_definitions(task_key),
    claimed_at timestamptz not null default now(),
    primary key (user_id, task_day, task_key)
);

-- Keys and amounts match DominoAchievements.cpp.
create table public.achievement_definitions (
    achievement_key text primary key check (achievement_key ~ '^[a-z0-9_]{3,40}$'),
    coins bigint not null check (coins between 1 and 5000),
    enabled boolean not null default true
);
insert into public.achievement_definitions(achievement_key, coins) values
    ('first_win', 50), ('domino_close', 50), ('fish', 75), ('big_hand', 100), ('dry_win', 150),
    ('streak_3', 100), ('streak_10', 400), ('regular_25', 150), ('online_10', 150),
    ('closer_50', 300), ('blitz_win', 75), ('legend', 500);

create table dominonline_private.achievement_claims (
    user_id uuid not null references public.profiles(id) on delete cascade,
    achievement_key text not null references public.achievement_definitions(achievement_key),
    claimed_at timestamptz not null default now(),
    primary key (user_id, achievement_key)
);

alter table public.daily_reward_ladder enable row level security;
alter table public.daily_task_definitions enable row level security;
alter table public.achievement_definitions enable row level security;
alter table dominonline_private.daily_reward_claims enable row level security;
alter table dominonline_private.daily_task_claims enable row level security;
alter table dominonline_private.achievement_claims enable row level security;
revoke all on public.daily_reward_ladder, public.daily_task_definitions, public.achievement_definitions,
    dominonline_private.daily_reward_claims, dominonline_private.daily_task_claims, dominonline_private.achievement_claims
    from public, anon, authenticated, service_role;
grant select on public.daily_reward_ladder, public.daily_task_definitions, public.achievement_definitions to authenticated;
grant select, insert, update, delete on public.daily_reward_ladder, public.daily_task_definitions, public.achievement_definitions to service_role;
create policy daily_reward_ladder_read on public.daily_reward_ladder for select to authenticated using (true);
create policy daily_task_definitions_read on public.daily_task_definitions for select to authenticated using (true);
create policy achievement_definitions_read on public.achievement_definitions for select to authenticated using (true);

create function dominonline_private.baku_today() returns date
language sql stable set search_path = '' as $$
    select (pg_catalog.now() at time zone 'Asia/Baku')::date;
$$;

-- Everyone gets the same three tasks on a given day.
create function dominonline_private.todays_tasks(task_day date)
returns setof public.daily_task_definitions
language sql stable set search_path = '' as $$
    select d.* from public.daily_task_definitions d
    where d.enabled
    order by pg_catalog.md5(d.task_key || ':' || task_day::text)
    limit 3;
$$;

create function dominonline_private.daily_caller() returns uuid
language sql stable set search_path = '' as $$
    select p.id from public.profiles p where p.id = auth.uid();
$$;

create function public.get_my_daily_status()
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.daily_caller();
    today date := dominonline_private.baku_today();
    last_claim dominonline_private.daily_reward_claims;
    next_day integer := 1;
begin
    if caller is null then return jsonb_build_object('error', 'daily_auth_required'); end if;
    select c.* into last_claim from dominonline_private.daily_reward_claims c
    where c.user_id = caller order by c.reward_day desc limit 1;
    if last_claim.reward_day = today then next_day := last_claim.streak_day;
    elsif last_claim.reward_day = today - 1 then next_day := last_claim.streak_day % 7 + 1;
    end if;
    return jsonb_build_object(
        'day', today::text,
        'claimed_today', coalesce(last_claim.reward_day = today, false),
        'streak_day', next_day,
        'ladder', (select jsonb_agg(l.coins order by l.streak_day) from public.daily_reward_ladder l),
        'tasks', coalesce((select jsonb_agg(jsonb_build_object(
                'key', t.task_key, 'target', t.target, 'coins', t.coins,
                'claimed', exists(select 1 from dominonline_private.daily_task_claims c
                                  where c.user_id = caller and c.task_day = today and c.task_key = t.task_key))
                order by t.task_key)
            from dominonline_private.todays_tasks(today) t), '[]'::jsonb),
        'achievements_claimed', coalesce((select jsonb_agg(c.achievement_key order by c.achievement_key)
            from dominonline_private.achievement_claims c where c.user_id = caller), '[]'::jsonb));
end;
$$;

create function public.claim_daily_reward()
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.daily_caller();
    today date := dominonline_private.baku_today();
    last_claim dominonline_private.daily_reward_claims;
    written dominonline_private.daily_reward_claims;
    next_day integer := 1;
    reward bigint;
    balance bigint;
begin
    if caller is null then return jsonb_build_object('error', 'daily_auth_required'); end if;
    select c.* into last_claim from dominonline_private.daily_reward_claims c
    where c.user_id = caller and c.reward_day < today order by c.reward_day desc limit 1;
    if last_claim.reward_day = today - 1 then next_day := last_claim.streak_day % 7 + 1; end if;
    select l.coins into reward from public.daily_reward_ladder l where l.streak_day = next_day;
    insert into dominonline_private.daily_reward_claims(user_id, reward_day, streak_day, coins)
    values (caller, today, next_day, reward)
    on conflict (user_id, reward_day) do nothing
    returning * into written;
    if written.user_id is null then
        select c.* into written from dominonline_private.daily_reward_claims c where c.user_id = caller and c.reward_day = today;
        return jsonb_build_object('already_claimed', true, 'streak_day', written.streak_day, 'coins', written.coins);
    end if;
    select a.coin_balance into balance from dominonline_private.apply_coins(caller, reward, 'daily_reward', 'daily:' || today::text) a;
    return jsonb_build_object('claimed', true, 'streak_day', next_day, 'coins', reward, 'coin_balance', balance);
end;
$$;

create function public.claim_daily_task(p_task_key text)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.daily_caller();
    today date := dominonline_private.baku_today();
    task public.daily_task_definitions;
    inserted boolean := false;
    balance bigint;
begin
    if caller is null then return jsonb_build_object('error', 'daily_auth_required'); end if;
    select t.* into task from dominonline_private.todays_tasks(today) t where t.task_key = p_task_key;
    if task.task_key is null then return jsonb_build_object('error', 'daily_task_not_today'); end if;
    insert into dominonline_private.daily_task_claims(user_id, task_day, task_key)
    values (caller, today, task.task_key)
    on conflict do nothing
    returning true into inserted;
    if not coalesce(inserted, false) then
        return jsonb_build_object('already_claimed', true, 'key', task.task_key);
    end if;
    select a.coin_balance into balance
    from dominonline_private.apply_coins(caller, task.coins, 'daily_reward', 'task:' || today::text || ':' || task.task_key) a;
    return jsonb_build_object('claimed', true, 'key', task.task_key, 'coins', task.coins, 'coin_balance', balance);
end;
$$;

create function public.get_my_achievement_claims()
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.daily_caller();
begin
    if caller is null then return jsonb_build_object('error', 'daily_auth_required'); end if;
    return jsonb_build_object('claimed', coalesce((select jsonb_agg(c.achievement_key order by c.achievement_key)
        from dominonline_private.achievement_claims c where c.user_id = caller), '[]'::jsonb));
end;
$$;

create function public.claim_achievement(p_achievement_key text)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.daily_caller();
    badge public.achievement_definitions;
    inserted boolean := false;
    balance bigint;
begin
    if caller is null then return jsonb_build_object('error', 'daily_auth_required'); end if;
    select d.* into badge from public.achievement_definitions d where d.achievement_key = p_achievement_key and d.enabled;
    if badge.achievement_key is null then return jsonb_build_object('error', 'achievement_unknown'); end if;
    insert into dominonline_private.achievement_claims(user_id, achievement_key)
    values (caller, badge.achievement_key)
    on conflict do nothing
    returning true into inserted;
    if not coalesce(inserted, false) then
        return jsonb_build_object('already_claimed', true, 'key', badge.achievement_key);
    end if;
    select a.coin_balance into balance
    from dominonline_private.apply_coins(caller, badge.coins, 'achievement', 'ach:' || badge.achievement_key) a;
    return jsonb_build_object('claimed', true, 'key', badge.achievement_key, 'coins', badge.coins, 'coin_balance', balance);
end;
$$;

revoke all on function dominonline_private.baku_today(), dominonline_private.todays_tasks(date), dominonline_private.daily_caller()
    from public, anon, authenticated, service_role;
revoke all on function public.get_my_daily_status(), public.claim_daily_reward(), public.claim_daily_task(text),
    public.get_my_achievement_claims(), public.claim_achievement(text)
    from public, anon, authenticated, service_role;
grant execute on function public.get_my_daily_status(), public.claim_daily_reward(), public.claim_daily_task(text),
    public.get_my_achievement_claims(), public.claim_achievement(text)
    to authenticated;
notify pgrst, 'reload schema';
commit;
