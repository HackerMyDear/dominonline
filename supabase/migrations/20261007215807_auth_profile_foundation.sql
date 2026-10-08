-- Dominonline account/profile foundation. No gameplay or reward logic.
-- Signup metadata is user input, never an authorization or economy source.
begin;

create schema dominonline_private authorization postgres;
revoke all on schema dominonline_private from public, anon, authenticated;

create table public.profiles (
    id uuid primary key references auth.users (id) on delete cascade,
    username text not null,
    display_name text not null,
    level integer not null default 1,
    xp bigint not null default 0,
    coins bigint not null default 0,
    created_at timestamptz not null default now(),
    updated_at timestamptz not null default now(),
    constraint profiles_username_format
        check (username collate "C" ~ '^[A-Za-z0-9_]{3,20}$'),
    constraint profiles_display_name_length
        check (char_length(display_name) between 1 and 64
               and char_length(btrim(display_name)) > 0),
    constraint profiles_level_positive check (level >= 1),
    constraint profiles_xp_nonnegative check (xp >= 0),
    constraint profiles_coins_nonnegative check (coins >= 0)
);

-- C collation makes ASCII case normalization independent of database locale.
-- The unique index arbitrates concurrent signups; no check-then-insert race.
create unique index profiles_username_case_insensitive_key
    on public.profiles (pg_catalog.lower(username collate "C"));

alter table public.profiles enable row level security;

-- Supabase default grants can otherwise include table-wide UPDATE/INSERT.
revoke all on table public.profiles from public, anon, authenticated, service_role;
grant select on table public.profiles to authenticated;
grant update (display_name) on table public.profiles to authenticated;
-- Trusted backend only. These privileges must never be shipped in Unreal.
grant select, insert, update, delete on table public.profiles to service_role;

create policy profiles_select_own
    on public.profiles for select to authenticated
    using ((select auth.uid()) = id);

create policy profiles_update_own_display_name
    on public.profiles for update to authenticated
    using ((select auth.uid()) = id)
    with check ((select auth.uid()) = id);

-- No client INSERT or DELETE policies or privileges.
-- RLS restricts rows; the column grant above restricts fields.

create function dominonline_private.create_profile_for_auth_user()
returns trigger
language plpgsql
security definer
set search_path = ''
as $function$
declare
    signup_username text;
    signup_display_name text;
begin
    -- Bind this privileged function to the Auth INSERT event only.
    -- auth.uid() is unavailable before a new signup has a session; NEW.id
    -- comes from auth.users, not from user-supplied metadata or RPC arguments.
    if tg_op <> 'INSERT' or tg_table_schema <> 'auth' or tg_table_name <> 'users' then
        raise exception using errcode = '42501', message = 'Invalid profile creation context';
    end if;

    if pg_catalog.jsonb_typeof(new.raw_user_meta_data -> 'username') is distinct from 'string' then
        raise exception using errcode = '23514', message = 'Signup requires a string username';
    end if;

    signup_username := new.raw_user_meta_data ->> 'username';
    if signup_username collate "C" !~ '^[A-Za-z0-9_]{3,20}$' then
        raise exception using errcode = '23514',
            message = 'Username must contain 3 to 20 ASCII letters, numbers, or underscores';
    end if;

    -- display_name is optional at signup; a missing/null value uses username.
    if new.raw_user_meta_data -> 'display_name' is null
       or new.raw_user_meta_data -> 'display_name' = 'null'::pg_catalog.jsonb then
        signup_display_name := signup_username;
    else
        if pg_catalog.jsonb_typeof(new.raw_user_meta_data -> 'display_name') <> 'string' then
            raise exception using errcode = '23514', message = 'Display name must be a string';
        end if;
        signup_display_name := pg_catalog.btrim(new.raw_user_meta_data ->> 'display_name');
        if pg_catalog.char_length(signup_display_name) not between 1 and 64 then
            raise exception using errcode = '23514', message = 'Display name must contain 1 to 64 characters';
        end if;
    end if;

    -- Whitelist only cosmetic input. Identity and economy fields cannot be
    -- overridden even if metadata includes id, level, xp, or coins.
    insert into public.profiles (id, username, display_name)
    values (new.id, signup_username, signup_display_name);
    return new;
end;
$function$;

alter function dominonline_private.create_profile_for_auth_user() owner to postgres;
revoke all on function dominonline_private.create_profile_for_auth_user()
    from public, anon, authenticated, service_role;

create trigger dominonline_auth_user_profile_created
    after insert on auth.users
    for each row execute function dominonline_private.create_profile_for_auth_user();

create function dominonline_private.set_profile_updated_at()
returns trigger
language plpgsql
security invoker
set search_path = ''
as $function$
begin
    new.updated_at := pg_catalog.clock_timestamp();
    return new;
end;
$function$;

alter function dominonline_private.set_profile_updated_at() owner to postgres;
revoke all on function dominonline_private.set_profile_updated_at()
    from public, anon, authenticated, service_role;

create trigger dominonline_profiles_updated_at
    before update on public.profiles
    for each row execute function dominonline_private.set_profile_updated_at();

comment on table public.profiles is
    'Private account profile. Clients can read their own row and update display_name only; economy changes require a trusted backend.';
comment on column public.profiles.username is
    '3-20 ASCII letters/digits/underscore; case-insensitively unique and not client-editable.';
comment on function dominonline_private.create_profile_for_auth_user() is
    'Internal Auth INSERT trigger only. Validates user input, uses NEW.id, and preserves server defaults for economy fields.';

commit;
