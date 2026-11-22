-- Audit 2026-11-22 (2.6.2): the admin panel only managed site content.
-- Adds admin-only RPCs for the /admin/ page:
--   * player search, ban and unban (Supabase Auth banned_until + signed-out sessions);
--   * reading and editing coin_reward_rules and xp_reward_rules;
--   * an audit log of every admin change made here.
-- Tournament management reuses the existing admin RPCs (get_tournaments(admin_view),
-- admin_tournament_action, tournament_operations_admin); nothing new is needed for them.
-- Every function checks the caller's own public.user_roles row (tournament_admin()).
begin;

create table dominonline_private.player_bans (
    user_id uuid primary key references auth.users(id) on delete cascade,
    reason text not null check (char_length(reason) between 3 and 200),
    banned_by uuid references auth.users(id) on delete set null,
    banned_at timestamptz not null default now(),
    banned_until timestamptz not null
);

create table dominonline_private.admin_audit_log (
    id uuid primary key default gen_random_uuid(),
    seq bigint generated always as identity,
    actor_id uuid references auth.users(id) on delete set null,
    action text not null check (action in ('ban', 'unban', 'coin_rule', 'xp_rule')),
    target text not null check (char_length(target) between 1 and 128),
    payload jsonb not null default '{}'::jsonb,
    created_at timestamptz not null default clock_timestamp()
);
create index admin_audit_log_seq_idx on dominonline_private.admin_audit_log(seq desc);

alter table dominonline_private.player_bans enable row level security;
alter table dominonline_private.admin_audit_log enable row level security;
revoke all on dominonline_private.player_bans, dominonline_private.admin_audit_log from public, anon, authenticated, service_role;

create function dominonline_private.require_admin() returns uuid
language plpgsql stable security definer set search_path = '' as $$
begin
    if not dominonline_private.tournament_admin() then
        raise exception using errcode = '42501', message = 'admin_required';
    end if;
    return auth.uid();
end;
$$;

-- Search by exact user id, or username / display name prefix (case-insensitive). At most 25 rows.
create function dominonline_private.admin_find_players(p_query text) returns jsonb
language plpgsql stable security definer set search_path = '' as $$
declare
    q text := btrim(coalesce(p_query, ''));
    pattern text;
begin
    perform dominonline_private.require_admin();
    if char_length(q) < 2 or char_length(q) > 64 then return '[]'::jsonb; end if;
    pattern := replace(replace(replace(lower(q), '\', '\\'), '%', '\%'), '_', '\_') || '%';
    return coalesce((select jsonb_agg(r.j order by r.username) from (
        select p.username, jsonb_build_object(
            'id', p.id, 'username', p.username, 'display_name', p.display_name, 'level', p.level, 'coins', p.coins,
            'created_at', p.created_at,
            'is_admin', exists (select 1 from public.user_roles x where x.user_id = p.id and x.role = 'admin'),
            'online_matches', (select count(*) from public.match_reward_events e where e.user_id = p.id and e.mode = 'online'),
            'banned_until', case when b.banned_until > now() then b.banned_until end,
            'ban_reason', case when b.banned_until > now() then b.reason end) as j
        from public.profiles p
        left join dominonline_private.player_bans b on b.user_id = p.id
        where p.id::text = lower(q) or lower(p.username) like pattern or lower(p.display_name) like pattern
        order by p.username
        limit 25) r), '[]'::jsonb);
end;
$$;

-- p_days null = permanent (100 years). A ban signs the player out of every session; the access
-- token they already hold expires on its own (at most the JWT lifetime, 1 hour by default).
create function dominonline_private.admin_set_player_ban(p_user uuid, p_banned boolean, p_reason text default null, p_days integer default null)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    actor uuid := dominonline_private.require_admin();
    clean_reason text := btrim(coalesce(p_reason, ''));
    until_at timestamptz;
begin
    if p_user is null or p_banned is null then return jsonb_build_object('error', 'admin_invalid_request'); end if;
    if not exists (select 1 from public.profiles p where p.id = p_user) then return jsonb_build_object('error', 'admin_player_not_found'); end if;
    if p_banned then
        if p_user = actor then return jsonb_build_object('error', 'admin_self_ban'); end if;
        if exists (select 1 from public.user_roles x where x.user_id = p_user and x.role = 'admin') then
            return jsonb_build_object('error', 'admin_target_is_admin');
        end if;
        if char_length(clean_reason) not between 3 and 200 then return jsonb_build_object('error', 'admin_ban_reason_required'); end if;
        if p_days is not null and p_days not between 1 and 3650 then return jsonb_build_object('error', 'admin_ban_days_invalid'); end if;
        until_at := now() + coalesce(p_days * interval '1 day', interval '100 years');
        insert into dominonline_private.player_bans(user_id, reason, banned_by, banned_at, banned_until)
        values (p_user, clean_reason, actor, now(), until_at)
        on conflict (user_id) do update set reason = excluded.reason, banned_by = excluded.banned_by,
            banned_at = excluded.banned_at, banned_until = excluded.banned_until;
        update auth.users u set banned_until = until_at where u.id = p_user;
        delete from auth.sessions s where s.user_id = p_user;
        insert into dominonline_private.admin_audit_log(actor_id, action, target, payload)
        values (actor, 'ban', p_user::text, jsonb_build_object('reason', clean_reason, 'banned_until', until_at));
        return jsonb_build_object('banned', true, 'user_id', p_user, 'banned_until', until_at);
    end if;
    delete from dominonline_private.player_bans b where b.user_id = p_user;
    update auth.users u set banned_until = null where u.id = p_user;
    insert into dominonline_private.admin_audit_log(actor_id, action, target, payload)
    values (actor, 'unban', p_user::text, jsonb_build_object('reason', nullif(clean_reason, '')));
    return jsonb_build_object('banned', false, 'user_id', p_user);
end;
$$;

create function dominonline_private.admin_list_bans() returns jsonb
language plpgsql stable security definer set search_path = '' as $$
begin
    perform dominonline_private.require_admin();
    return coalesce((select jsonb_agg(jsonb_build_object('user_id', b.user_id, 'username', p.username,
            'display_name', p.display_name, 'reason', b.reason, 'banned_at', b.banned_at, 'banned_until', b.banned_until,
            'banned_by', (select a.username from public.profiles a where a.id = b.banned_by))
            order by b.banned_at desc)
        from dominonline_private.player_bans b join public.profiles p on p.id = b.user_id
        where b.banned_until > now()), '[]'::jsonb);
end;
$$;

create function dominonline_private.admin_get_reward_rules() returns jsonb
language plpgsql stable security definer set search_path = '' as $$
begin
    perform dominonline_private.require_admin();
    return jsonb_build_object(
        'coin', coalesce((select jsonb_agg(to_jsonb(c) order by c.source) from public.coin_reward_rules c), '[]'::jsonb),
        'xp', coalesce((select jsonb_agg(to_jsonb(x) order by x.source) from public.xp_reward_rules x), '[]'::jsonb));
end;
$$;

-- Bounds keep a typo from flooding the economy: 0..1000 per match, 0..5000 with an ad.
create function dominonline_private.admin_set_coin_reward_rule(p_source text, p_normal_amount bigint,
    p_rewarded_total_amount bigint, p_enabled boolean, p_rewarded_enabled boolean)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    actor uuid := dominonline_private.require_admin();
    before_row public.coin_reward_rules;
    after_row public.coin_reward_rules;
begin
    if p_normal_amount is null or p_rewarded_total_amount is null or p_enabled is null or p_rewarded_enabled is null
       or p_normal_amount not between 0 and 1000 or p_rewarded_total_amount not between p_normal_amount and 5000
       or (p_enabled and p_normal_amount = 0) then
        return jsonb_build_object('error', 'admin_rule_invalid');
    end if;
    select * into before_row from public.coin_reward_rules c where c.source = p_source for update;
    if before_row.source is null then return jsonb_build_object('error', 'admin_rule_unknown'); end if;
    update public.coin_reward_rules c set normal_amount = p_normal_amount, rewarded_total_amount = p_rewarded_total_amount,
        enabled = p_enabled, rewarded_enabled = p_rewarded_enabled
    where c.source = p_source returning * into after_row;
    insert into dominonline_private.admin_audit_log(actor_id, action, target, payload)
    values (actor, 'coin_rule', p_source, jsonb_build_object('before', to_jsonb(before_row), 'after', to_jsonb(after_row)));
    return jsonb_build_object('updated', true, 'rule', to_jsonb(after_row));
end;
$$;

create function dominonline_private.admin_set_xp_reward_rule(p_source text, p_xp_amount bigint, p_enabled boolean)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    actor uuid := dominonline_private.require_admin();
    before_row public.xp_reward_rules;
    after_row public.xp_reward_rules;
begin
    if p_xp_amount is null or p_enabled is null or p_xp_amount not between 0 and 1000 then
        return jsonb_build_object('error', 'admin_rule_invalid');
    end if;
    select * into before_row from public.xp_reward_rules x where x.source = p_source for update;
    if before_row.source is null then return jsonb_build_object('error', 'admin_rule_unknown'); end if;
    update public.xp_reward_rules x set xp_amount = p_xp_amount, enabled = p_enabled
    where x.source = p_source returning * into after_row;
    insert into dominonline_private.admin_audit_log(actor_id, action, target, payload)
    values (actor, 'xp_rule', p_source, jsonb_build_object('before', to_jsonb(before_row), 'after', to_jsonb(after_row)));
    return jsonb_build_object('updated', true, 'rule', to_jsonb(after_row));
end;
$$;

create function dominonline_private.admin_get_audit_log(p_limit integer default 50) returns jsonb
language plpgsql stable security definer set search_path = '' as $$
begin
    perform dominonline_private.require_admin();
    return coalesce((select jsonb_agg(jsonb_build_object('action', l.action, 'target', l.target, 'payload', l.payload,
            'created_at', l.created_at, 'actor', (select p.username from public.profiles p where p.id = l.actor_id))
            order by l.seq desc)
        from (select * from dominonline_private.admin_audit_log a order by a.seq desc
              limit least(greatest(coalesce(p_limit, 50), 1), 200)) l), '[]'::jsonb);
end;
$$;

create function public.admin_find_players(p_query text) returns jsonb
language sql stable security invoker set search_path = '' as $$ select dominonline_private.admin_find_players(p_query); $$;
create function public.admin_set_player_ban(p_user uuid, p_banned boolean, p_reason text default null, p_days integer default null) returns jsonb
language sql security invoker set search_path = '' as $$ select dominonline_private.admin_set_player_ban(p_user, p_banned, p_reason, p_days); $$;
create function public.admin_list_bans() returns jsonb
language sql stable security invoker set search_path = '' as $$ select dominonline_private.admin_list_bans(); $$;
create function public.admin_get_reward_rules() returns jsonb
language sql stable security invoker set search_path = '' as $$ select dominonline_private.admin_get_reward_rules(); $$;
create function public.admin_set_coin_reward_rule(p_source text, p_normal_amount bigint, p_rewarded_total_amount bigint,
    p_enabled boolean, p_rewarded_enabled boolean) returns jsonb
language sql security invoker set search_path = '' as $$
    select dominonline_private.admin_set_coin_reward_rule(p_source, p_normal_amount, p_rewarded_total_amount, p_enabled, p_rewarded_enabled); $$;
create function public.admin_set_xp_reward_rule(p_source text, p_xp_amount bigint, p_enabled boolean) returns jsonb
language sql security invoker set search_path = '' as $$ select dominonline_private.admin_set_xp_reward_rule(p_source, p_xp_amount, p_enabled); $$;
create function public.admin_get_audit_log(p_limit integer default 50) returns jsonb
language sql stable security invoker set search_path = '' as $$ select dominonline_private.admin_get_audit_log(p_limit); $$;

revoke all on function dominonline_private.require_admin(),
    dominonline_private.admin_find_players(text), dominonline_private.admin_set_player_ban(uuid, boolean, text, integer),
    dominonline_private.admin_list_bans(), dominonline_private.admin_get_reward_rules(),
    dominonline_private.admin_set_coin_reward_rule(text, bigint, bigint, boolean, boolean),
    dominonline_private.admin_set_xp_reward_rule(text, bigint, boolean), dominonline_private.admin_get_audit_log(integer),
    public.admin_find_players(text), public.admin_set_player_ban(uuid, boolean, text, integer), public.admin_list_bans(),
    public.admin_get_reward_rules(), public.admin_set_coin_reward_rule(text, bigint, bigint, boolean, boolean),
    public.admin_set_xp_reward_rule(text, bigint, boolean), public.admin_get_audit_log(integer)
    from public, anon, authenticated, service_role;
-- Players reach the private bodies only through the wrappers; each body re-checks the admin role.
grant execute on function
    dominonline_private.admin_find_players(text), dominonline_private.admin_set_player_ban(uuid, boolean, text, integer),
    dominonline_private.admin_list_bans(), dominonline_private.admin_get_reward_rules(),
    dominonline_private.admin_set_coin_reward_rule(text, bigint, bigint, boolean, boolean),
    dominonline_private.admin_set_xp_reward_rule(text, bigint, boolean), dominonline_private.admin_get_audit_log(integer),
    public.admin_find_players(text), public.admin_set_player_ban(uuid, boolean, text, integer), public.admin_list_bans(),
    public.admin_get_reward_rules(), public.admin_set_coin_reward_rule(text, bigint, bigint, boolean, boolean),
    public.admin_set_xp_reward_rule(text, bigint, boolean), public.admin_get_audit_log(integer)
    to authenticated;
notify pgrst, 'reload schema';
commit;
