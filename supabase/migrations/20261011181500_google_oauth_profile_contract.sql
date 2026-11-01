-- Keep the canonical auth.users -> public.profiles trigger compatible with
-- first-time Google OAuth users. Password signup behavior remains unchanged.
create or replace function dominonline_private.create_profile_for_auth_user()
returns trigger
language plpgsql
security definer
set search_path = ''
as $function$
declare
    signup_username text;
    signup_display_name text;
    is_google_identity boolean;
begin
    if tg_op <> 'INSERT' or tg_table_schema <> 'auth' or tg_table_name <> 'users' then
        raise exception using errcode = '42501', message = 'Invalid profile creation context';
    end if;

    is_google_identity := coalesce(new.raw_app_meta_data ->> 'provider', '') = 'google'
        or coalesce(new.raw_app_meta_data -> 'providers', '[]'::pg_catalog.jsonb) ? 'google';

    if pg_catalog.jsonb_typeof(new.raw_user_meta_data -> 'username') = 'string' then
        signup_username := new.raw_user_meta_data ->> 'username';
    elsif is_google_identity then
        -- UUID-derived, collision-free and stable. It does not trust the email,
        -- provider subject, display name, or other mutable Google metadata.
        signup_username := 'g_' || pg_catalog.substr(pg_catalog.replace(new.id::text, '-', ''), 1, 18);
    else
        raise exception using errcode = '23514', message = 'Signup requires a string username';
    end if;

    if signup_username collate "C" !~ '^[A-Za-z0-9_]{3,20}$' then
        raise exception using errcode = '23514',
            message = 'Username must contain 3 to 20 ASCII letters, numbers, or underscores';
    end if;

    if new.raw_user_meta_data -> 'display_name' is not null
       and new.raw_user_meta_data -> 'display_name' <> 'null'::pg_catalog.jsonb then
        if pg_catalog.jsonb_typeof(new.raw_user_meta_data -> 'display_name') <> 'string' then
            raise exception using errcode = '23514', message = 'Display name must be a string';
        end if;
        signup_display_name := pg_catalog.btrim(new.raw_user_meta_data ->> 'display_name');
    elsif is_google_identity and pg_catalog.jsonb_typeof(new.raw_user_meta_data -> 'full_name') = 'string' then
        signup_display_name := pg_catalog.btrim(new.raw_user_meta_data ->> 'full_name');
    elsif is_google_identity and pg_catalog.jsonb_typeof(new.raw_user_meta_data -> 'name') = 'string' then
        signup_display_name := pg_catalog.btrim(new.raw_user_meta_data ->> 'name');
    else
        signup_display_name := signup_username;
    end if;

    if pg_catalog.char_length(signup_display_name) not between 1 and 64 then
        signup_display_name := signup_username;
    end if;

    insert into public.profiles (id, username, display_name)
    values (new.id, signup_username, signup_display_name);
    return new;
end;
$function$;

alter function dominonline_private.create_profile_for_auth_user() owner to postgres;
revoke all on function dominonline_private.create_profile_for_auth_user()
    from public, anon, authenticated, service_role;

comment on function dominonline_private.create_profile_for_auth_user() is
    'Creates one canonical profile for password or Google Auth inserts; Google fallback usernames derive only from auth.users.id.';
