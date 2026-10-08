-- Backend role and read-only progression foundation. No gameplay XP or coins awarded.
begin;

create table public.user_roles (
    user_id uuid primary key references auth.users(id) on delete cascade,
    role text not null check (role in ('player','admin')),
    created_at timestamptz not null default now(),
    updated_at timestamptz not null default now()
);
alter table public.user_roles enable row level security;
revoke all on public.user_roles from public, anon, authenticated, service_role;
grant select on public.user_roles to authenticated;
grant select, insert, update, delete on public.user_roles to service_role;
create policy user_roles_read_own on public.user_roles for select to authenticated
    using ((select auth.uid()) = user_id);
create trigger dominonline_user_roles_updated_at before update on public.user_roles
    for each row execute function dominonline_private.set_profile_updated_at();

create function public.get_my_role() returns text
language plpgsql stable security invoker set search_path = '' as $$
declare caller uuid := auth.uid();
begin
    if caller is null then raise exception using errcode='42501', message='Authentication required'; end if;
    return coalesce((select r.role from public.user_roles r where r.user_id=caller),'player');
end $$;
revoke all on function public.get_my_role() from public, anon, authenticated, service_role;
grant execute on function public.get_my_role() to authenticated;

create table public.level_definitions (
    level integer primary key check (level >= 1),
    xp_required bigint not null unique check (xp_required >= 0),
    display_name text check (display_name is null or char_length(display_name) between 1 and 64),
    created_at timestamptz not null default now(),
    constraint level_definitions_base check ((level=1 and xp_required=0) or (level>1 and xp_required>0))
);
alter table public.level_definitions enable row level security;
revoke all on public.level_definitions from public, anon, authenticated, service_role;
grant select on public.level_definitions to authenticated;
grant select, insert, update, delete on public.level_definitions to service_role;
create policy level_definitions_read on public.level_definitions for select to authenticated using (true);
insert into public.level_definitions(level,xp_required) values (1,0),(2,100),(3,200),(4,300),(5,400);

-- Validate the entire resulting curve, including multi-row edits. Backend must
-- recompute cached profile levels through a reviewed migration when changing a curve.
create function dominonline_private.validate_level_curve() returns trigger
language plpgsql security invoker set search_path = '' as $$
begin
    if not exists(select 1 from public.level_definitions where level=1 and xp_required=0)
       or exists(select 1 from (select xp_required, lag(xp_required) over(order by level) as previous
                               from public.level_definitions) curve where xp_required <= previous) then
        raise exception using errcode='23514', message='Level curve requires level 1 at zero and strictly increasing thresholds';
    end if;
    return null;
end $$;
revoke all on function dominonline_private.validate_level_curve() from public,anon,authenticated,service_role;
create trigger dominonline_level_curve_validated after insert or update or delete on public.level_definitions
    for each statement execute function dominonline_private.validate_level_curve();

create function dominonline_private.resolve_level(total_xp bigint) returns integer
language plpgsql stable security invoker set search_path = '' as $$
begin
    if total_xp is null or total_xp < 0 then
        raise exception using errcode='22023', message='XP must be nonnegative';
    end if;
    return greatest(1,coalesce((select max(d.level) from public.level_definitions d where d.xp_required <= total_xp),1));
end $$;
revoke all on function dominonline_private.resolve_level(bigint) from public,anon,authenticated,service_role;
grant usage on schema dominonline_private to service_role;
grant execute on function dominonline_private.resolve_level(bigint) to service_role;

create function dominonline_private.derive_profile_level() returns trigger
language plpgsql security invoker set search_path = '' as $$
begin
    new.level := dominonline_private.resolve_level(new.xp);
    return new;
end $$;
revoke all on function dominonline_private.derive_profile_level() from public,anon,authenticated,service_role;
create trigger dominonline_profile_level_derived before insert or update of xp,level on public.profiles
    for each row execute function dominonline_private.derive_profile_level();

create table public.xp_transactions (
    id uuid primary key default gen_random_uuid(),
    user_id uuid not null references public.profiles(id) on delete cascade,
    amount bigint not null check (amount <> 0),
    source text not null check (source in ('online_match','vs_computer','tournament','daily_reward','achievement','admin_grant')),
    reference_id text check (reference_id is null or char_length(reference_id) between 1 and 128),
    balance_after bigint not null check (balance_after >= 0),
    created_at timestamptz not null default now()
);
create index xp_transactions_user_created_idx on public.xp_transactions(user_id,created_at desc);
-- A caller with a stable event reference cannot accidentally apply an award twice.
create unique index xp_transactions_event_key on public.xp_transactions(user_id,source,reference_id)
    where reference_id is not null;
alter table public.xp_transactions enable row level security;
revoke all on public.xp_transactions from public,anon,authenticated,service_role;
grant select,insert on public.xp_transactions to service_role;

create function dominonline_private.apply_xp(target_user uuid, delta bigint, award_source text, event_reference text default null)
returns table(transaction_id uuid,total_xp bigint,resolved_level integer)
language plpgsql security invoker set search_path = '' as $$
declare previous_xp bigint; next_xp numeric; written_id uuid;
begin
    if target_user is null or delta is null or delta=0
       or award_source is null or award_source not in ('online_match','vs_computer','tournament','daily_reward','achievement','admin_grant')
       or (event_reference is not null and char_length(event_reference) not between 1 and 128) then
        raise exception using errcode='22023', message='Invalid XP transaction';
    end if;
    select p.xp into previous_xp from public.profiles p where p.id=target_user for update;
    if not found then raise exception using errcode='22023', message='Profile not found'; end if;
    next_xp := previous_xp::numeric + delta::numeric;
    if next_xp < 0 or next_xp > 9223372036854775807::numeric then
        raise exception using errcode='22003', message='XP balance outside bigint range';
    end if;
    insert into public.xp_transactions(user_id,amount,source,reference_id,balance_after)
        values(target_user,delta,award_source,event_reference,next_xp::bigint) returning id into written_id;
    update public.profiles p set xp=next_xp::bigint where p.id=target_user;
    return query select written_id,p.xp,p.level from public.profiles p where p.id=target_user;
end $$;
revoke all on function dominonline_private.apply_xp(uuid,bigint,text,text) from public,anon,authenticated,service_role;
grant execute on function dominonline_private.apply_xp(uuid,bigint,text,text) to service_role;

-- Own profile RLS and column grants still apply; no target UUID argument.
create function public.get_my_progression()
returns table(level integer,total_xp bigint,level_start_xp bigint,next_level integer,next_level_xp bigint)
language plpgsql stable security invoker set search_path = '' as $$
declare caller uuid := auth.uid();
begin
    if caller is null then raise exception using errcode='42501', message='Authentication required'; end if;
    return query
        select p.level,p.xp,d.xp_required,n.level,n.xp_required
        from public.profiles p join public.level_definitions d on d.level=p.level
        left join lateral(select ld.level,ld.xp_required from public.level_definitions ld
                          where ld.level>p.level order by ld.level limit 1) n on true
        where p.id=caller;
end $$;
revoke all on function public.get_my_progression() from public,anon,authenticated,service_role;
grant execute on function public.get_my_progression() to authenticated;

comment on table public.user_roles is 'Backend-controlled roles. Missing row is player. Signup metadata and email are never authorization sources.';
comment on column public.level_definitions.xp_required is 'Total cumulative XP needed to reach the level. Starter curve: levels 1-5 at 100 XP intervals.';
comment on table public.xp_transactions is 'Trusted append-only XP audit; no client access. Stable event references prevent duplicate awards.';
comment on function dominonline_private.apply_xp(uuid,bigint,text,text) is 'Service/backend-only atomic locked XP award. No gameplay caller yet. Never expose service credentials to Unreal.';
comment on function public.get_my_progression() is 'Read-only own progression. Null next-level fields mean maximum currently defined level.';

commit;
