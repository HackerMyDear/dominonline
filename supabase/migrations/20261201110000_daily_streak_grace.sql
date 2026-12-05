-- Forgive one missed Baku day per rolling seven-day period.
begin;

alter table dominonline_private.daily_reward_claims
    add column grace boolean not null default false;

create or replace function public.get_my_daily_status()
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
    elsif last_claim.reward_day = today - 2 and not exists (
        select 1 from dominonline_private.daily_reward_claims c
        where c.user_id = caller and c.grace and c.reward_day > today - 7
    ) then next_day := last_claim.streak_day % 7 + 1;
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

create or replace function public.claim_daily_reward()
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.daily_caller();
    today date := dominonline_private.baku_today();
    last_claim dominonline_private.daily_reward_claims;
    written dominonline_private.daily_reward_claims;
    next_day integer := 1;
    grace_used boolean := false;
    reward bigint;
    balance bigint;
begin
    if caller is null then return jsonb_build_object('error', 'daily_auth_required'); end if;
    select c.* into last_claim from dominonline_private.daily_reward_claims c
    where c.user_id = caller and c.reward_day < today order by c.reward_day desc limit 1;
    if last_claim.reward_day = today - 1 then next_day := last_claim.streak_day % 7 + 1;
    elsif last_claim.reward_day = today - 2 and not exists (
        select 1 from dominonline_private.daily_reward_claims c
        where c.user_id = caller and c.grace and c.reward_day > today - 7
    ) then
        next_day := last_claim.streak_day % 7 + 1;
        grace_used := true;
    end if;
    select l.coins into reward from public.daily_reward_ladder l where l.streak_day = next_day;
    insert into dominonline_private.daily_reward_claims(user_id, reward_day, streak_day, coins, grace)
    values (caller, today, next_day, reward, grace_used)
    on conflict (user_id, reward_day) do nothing
    returning * into written;
    if written.user_id is null then
        select c.* into written from dominonline_private.daily_reward_claims c where c.user_id = caller and c.reward_day = today;
        return jsonb_build_object('already_claimed', true, 'streak_day', written.streak_day, 'coins', written.coins);
    end if;
    select a.coin_balance into balance from dominonline_private.apply_coins(caller, reward, 'daily_reward', 'daily:' || today::text) a;
    return jsonb_build_object('claimed', true, 'streak_day', next_day, 'coins', reward, 'coin_balance', balance)
        || case when grace_used then jsonb_build_object('grace_used', true) else '{}'::jsonb end;
end;
$$;

-- CREATE OR REPLACE retains the existing function ownership and execute grants.
notify pgrst, 'reload schema';
commit;
