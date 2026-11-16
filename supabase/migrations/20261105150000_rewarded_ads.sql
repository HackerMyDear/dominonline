-- Rewarded ads (ADS_PLAN.md): "free coins" pays 25 -> 50 -> 75 per Baku day, and the daily
-- bonus can be doubled once after it is collected.
-- A client may only open a grant and read its own grants. Coins are credited by
-- confirm_ad_reward alone, which only the service role may call: the Worker calls it after it
-- verifies Google's signed AdMob server-side verification (SSV) callback. The amount always
-- comes from this database, never from the client or the callback.
begin;

-- Ledger source for ad coins.
do $$
declare c record;
begin
    for c in select con.conname from pg_catalog.pg_constraint con
             where con.conrelid = 'public.coin_transactions'::regclass and con.contype = 'c'
               and pg_catalog.pg_get_constraintdef(con.oid) like '%daily_reward%'
    loop
        execute format('alter table public.coin_transactions drop constraint %I', c.conname);
    end loop;
end $$;
alter table public.coin_transactions add constraint coin_transactions_source_check
    check (source in ('match_reward','admin_grant','purchase','correction','daily_reward','achievement','ad_reward'));

-- Same body as the economy foundation, plus 'ad_reward'. Grants on the function are kept.
create or replace function dominonline_private.apply_coins(target_user uuid,delta bigint,award_source text,event_reference text default null)
returns table(transaction_id uuid,coin_balance bigint)
language plpgsql security invoker set search_path='' as $$
declare previous bigint; next_balance numeric; written uuid;
begin
 if target_user is null or delta is null or delta=0 or award_source is null
    or award_source not in ('match_reward','admin_grant','purchase','correction','daily_reward','achievement','ad_reward')
    or (event_reference is not null and char_length(event_reference) not between 1 and 128) then
    raise exception using errcode='22023',message='Invalid coin transaction'; end if;
 select p.coins into previous from public.profiles p where p.id=target_user for update;
 if not found then raise exception using errcode='22023',message='Profile not found'; end if;
 next_balance:=previous::numeric+delta::numeric;
 if next_balance<0 or next_balance>9223372036854775807::numeric then raise exception using errcode='22003',message='Coin balance outside bigint range'; end if;
 insert into public.coin_transactions(user_id,amount,source,reference_id,balance_after)
 values(target_user,delta,award_source,event_reference,next_balance::bigint) returning id into written;
 update public.profiles p set coins=next_balance::bigint where p.id=target_user;
 return query select written,next_balance::bigint;
end $$;

-- Coins for each free-coins ad of the day, in order. The number of rows is the daily limit.
create table public.ad_reward_ladder (
    step integer primary key check (step between 1 and 10),
    coins bigint not null check (coins between 1 and 10000)
);
insert into public.ad_reward_ladder(step, coins) values (1, 25), (2, 50), (3, 75);

create table dominonline_private.ad_reward_grants (
    id uuid primary key default gen_random_uuid(),
    user_id uuid not null references public.profiles(id) on delete cascade,
    placement text not null check (placement in ('free_coins', 'daily_double')),
    reward_day date not null,
    status text not null default 'pending' check (status in ('pending', 'granted', 'rejected')),
    step integer check (step between 1 and 10),
    coins bigint check (coins > 0),
    provider_transaction_id text unique check (provider_transaction_id is null or char_length(provider_transaction_id) between 1 and 128),
    ad_unit text check (ad_unit is null or char_length(ad_unit) between 1 and 128),
    reject_reason text check (reject_reason is null or reject_reason in ('limit', 'expired')),
    created_at timestamptz not null default now(),
    expires_at timestamptz not null,
    resolved_at timestamptz,
    check ((status = 'granted') = (coins is not null)),
    check ((status = 'pending') = (provider_transaction_id is null))
);
create index ad_reward_grants_user_day_idx on dominonline_private.ad_reward_grants(user_id, reward_day, placement, status);
-- Belt and braces under the locks: one paid step per day, one paid double per day.
create unique index ad_reward_grants_one_step on dominonline_private.ad_reward_grants(user_id, reward_day, step)
    where placement = 'free_coins' and status = 'granted';
create unique index ad_reward_grants_one_double on dominonline_private.ad_reward_grants(user_id, reward_day)
    where placement = 'daily_double' and status = 'granted';

alter table public.ad_reward_ladder enable row level security;
alter table dominonline_private.ad_reward_grants enable row level security;
revoke all on public.ad_reward_ladder, dominonline_private.ad_reward_grants from public, anon, authenticated, service_role;
grant select on public.ad_reward_ladder to authenticated;
grant select, insert, update, delete on public.ad_reward_ladder to service_role;
grant select on dominonline_private.ad_reward_grants to service_role;
create policy ad_reward_ladder_read on public.ad_reward_ladder for select to authenticated using (true);

create function public.get_my_ad_status()
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.daily_caller();
    today date := dominonline_private.baku_today();
    used integer;
    ladder_size integer;
    next_coins bigint;
    claim_coins bigint;
    doubled boolean;
begin
    if caller is null then return jsonb_build_object('error', 'ad_auth_required'); end if;
    select count(*) into used from dominonline_private.ad_reward_grants g
    where g.user_id = caller and g.reward_day = today and g.placement = 'free_coins' and g.status = 'granted';
    select count(*) into ladder_size from public.ad_reward_ladder;
    select l.coins into next_coins from public.ad_reward_ladder l where l.step = used + 1;
    select c.coins into claim_coins from dominonline_private.daily_reward_claims c where c.user_id = caller and c.reward_day = today;
    select exists(select 1 from dominonline_private.ad_reward_grants g
        where g.user_id = caller and g.reward_day = today and g.placement = 'daily_double' and g.status = 'granted') into doubled;
    return jsonb_build_object(
        'day', today::text,
        'free_coins_used', least(used, ladder_size),
        'free_coins_limit', ladder_size,
        'free_coins_ladder', coalesce((select jsonb_agg(l.coins order by l.step) from public.ad_reward_ladder l), '[]'::jsonb),
        'next_free_coins', coalesce(next_coins, 0),
        'daily_double_available', claim_coins is not null and not doubled,
        'daily_double_done', doubled,
        'daily_double_coins', coalesce(claim_coins, 0));
end;
$$;

-- Opens a grant for one ad. Its id goes to Google as SSV custom data; the coins shown are a
-- preview, the real amount is decided when Google's callback is confirmed.
create function public.begin_ad_reward(p_placement text)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.daily_caller();
    today date := dominonline_private.baku_today();
    opened integer;
    used integer := 0;
    preview bigint;
    written uuid;
begin
    if caller is null then return jsonb_build_object('error', 'ad_auth_required'); end if;
    if p_placement is null or p_placement not in ('free_coins', 'daily_double') then
        return jsonb_build_object('error', 'ad_invalid_placement');
    end if;
    -- One player's grants are decided one at a time (same lock order as confirm_ad_reward).
    perform 1 from public.profiles p where p.id = caller for update;
    delete from dominonline_private.ad_reward_grants g
    where g.user_id = caller and g.status = 'pending' and g.expires_at < now() - interval '2 days';
    select count(*) into opened from dominonline_private.ad_reward_grants g where g.user_id = caller and g.reward_day = today;
    if opened >= 30 then return jsonb_build_object('error', 'ad_too_many_requests'); end if;
    if p_placement = 'free_coins' then
        select count(*) into used from dominonline_private.ad_reward_grants g
        where g.user_id = caller and g.reward_day = today and g.placement = 'free_coins' and g.status = 'granted';
        select l.coins into preview from public.ad_reward_ladder l where l.step = used + 1;
        if preview is null then return jsonb_build_object('error', 'ad_limit_reached'); end if;
    else
        select c.coins into preview from dominonline_private.daily_reward_claims c where c.user_id = caller and c.reward_day = today;
        if preview is null then return jsonb_build_object('error', 'daily_not_claimed'); end if;
        if exists(select 1 from dominonline_private.ad_reward_grants g
            where g.user_id = caller and g.reward_day = today and g.placement = 'daily_double' and g.status = 'granted') then
            return jsonb_build_object('error', 'daily_already_doubled');
        end if;
    end if;
    insert into dominonline_private.ad_reward_grants(user_id, placement, reward_day, expires_at)
    values (caller, p_placement, today, now() + interval '60 minutes')
    returning id into written;
    return jsonb_build_object('grant_id', written, 'placement', p_placement, 'coins', preview,
        'step', case when p_placement = 'free_coins' then used + 1 else 1 end);
end;
$$;

-- The client polls its own grant after the ad closes.
create function public.get_ad_reward(p_grant uuid)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.daily_caller();
    g dominonline_private.ad_reward_grants;
begin
    if caller is null then return jsonb_build_object('error', 'ad_auth_required'); end if;
    select * into g from dominonline_private.ad_reward_grants r where r.id = p_grant and r.user_id = caller;
    if not found then return jsonb_build_object('error', 'ad_grant_not_found'); end if;
    return jsonb_build_object('grant_id', g.id, 'placement', g.placement,
        'status', case when g.status = 'pending' and g.expires_at < now() then 'expired' else g.status end,
        'coins', coalesce(g.coins, 0));
end;
$$;

-- Service role only: the Worker calls this after verifying Google's signed SSV callback.
-- Idempotent per Google transaction id. Never trusts the callback's reward amount.
create function public.confirm_ad_reward(p_grant uuid, p_user uuid, p_transaction text, p_ad_unit text)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    g dominonline_private.ad_reward_grants;
    prior dominonline_private.ad_reward_grants;
    used integer;
    award bigint;
    paid_step integer;
    balance bigint;
begin
    if p_grant is null or p_user is null or p_transaction is null or char_length(p_transaction) not between 1 and 128
        or (p_ad_unit is not null and char_length(p_ad_unit) not between 1 and 128) then
        return jsonb_build_object('result', 'invalid');
    end if;
    -- Lock order: profile, then grant (begin_ad_reward and apply_coins lock the profile too).
    perform 1 from public.profiles p where p.id = p_user for update;
    if not found then return jsonb_build_object('result', 'unknown_grant'); end if;
    select * into prior from dominonline_private.ad_reward_grants r where r.provider_transaction_id = p_transaction;
    if found then
        return jsonb_build_object('result', 'duplicate', 'grant_id', prior.id, 'status', prior.status, 'coins', coalesce(prior.coins, 0));
    end if;
    select * into g from dominonline_private.ad_reward_grants r where r.id = p_grant for update;
    if not found or g.user_id <> p_user then return jsonb_build_object('result', 'unknown_grant'); end if;
    if g.status <> 'pending' then
        return jsonb_build_object('result', 'already_resolved', 'grant_id', g.id, 'status', g.status);
    end if;
    if g.expires_at < now() then
        update dominonline_private.ad_reward_grants r
        set status = 'rejected', reject_reason = 'expired', provider_transaction_id = p_transaction, ad_unit = p_ad_unit, resolved_at = now()
        where r.id = g.id;
        return jsonb_build_object('result', 'rejected', 'grant_id', g.id, 'reason', 'expired');
    end if;
    if g.placement = 'free_coins' then
        select count(*) into used from dominonline_private.ad_reward_grants r
        where r.user_id = g.user_id and r.reward_day = g.reward_day and r.placement = 'free_coins' and r.status = 'granted';
        paid_step := used + 1;
        select l.coins into award from public.ad_reward_ladder l where l.step = paid_step;
    elsif not exists(select 1 from dominonline_private.ad_reward_grants r
        where r.user_id = g.user_id and r.reward_day = g.reward_day and r.placement = 'daily_double' and r.status = 'granted') then
        select c.coins into award from dominonline_private.daily_reward_claims c where c.user_id = g.user_id and c.reward_day = g.reward_day;
    end if;
    if award is null then
        update dominonline_private.ad_reward_grants r
        set status = 'rejected', reject_reason = 'limit', provider_transaction_id = p_transaction, ad_unit = p_ad_unit, resolved_at = now()
        where r.id = g.id;
        return jsonb_build_object('result', 'rejected', 'grant_id', g.id, 'reason', 'limit');
    end if;
    select a.coin_balance into balance from dominonline_private.apply_coins(g.user_id, award, 'ad_reward', 'ad:' || g.id::text) a;
    update dominonline_private.ad_reward_grants r
    set status = 'granted', step = paid_step, coins = award, provider_transaction_id = p_transaction, ad_unit = p_ad_unit, resolved_at = now()
    where r.id = g.id;
    return jsonb_build_object('result', 'granted', 'grant_id', g.id, 'coins', award, 'coin_balance', balance);
end;
$$;

revoke all on function public.get_my_ad_status(), public.begin_ad_reward(text), public.get_ad_reward(uuid),
    public.confirm_ad_reward(uuid, uuid, text, text)
    from public, anon, authenticated, service_role;
grant execute on function public.get_my_ad_status(), public.begin_ad_reward(text), public.get_ad_reward(uuid) to authenticated;
grant execute on function public.confirm_ad_reward(uuid, uuid, text, text) to service_role;
notify pgrst, 'reload schema';
commit;
