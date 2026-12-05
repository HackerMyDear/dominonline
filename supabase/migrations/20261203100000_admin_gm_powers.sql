-- Admin / GM powers (owner request 2026-12-03, contract: Docs/ADMIN_GM_PLAN.md).
-- Auditor reads (dashboard, player card, reports, matches, cosmetics, config) and GM writes (coins, XP, items,
-- rename, admin role, messages, announcements, shop items, weekly cup, seasons, reports). Every function
-- re-checks the admin role on the server; every write is audited; every write that touches a player drops a
-- personal message into that player's in-game inbox. Players read global announcements and their own messages.

alter table dominonline_private.admin_audit_log drop constraint admin_audit_log_action_check;
alter table dominonline_private.admin_audit_log add constraint admin_audit_log_action_check
    check (action in ('ban', 'unban', 'coin_rule', 'xp_rule', 'unlock_cosmetics', 'coins', 'xp', 'grant_item',
        'revoke_item', 'rename', 'role', 'message', 'announcement', 'cosmetic', 'config', 'season', 'report'));

create table dominonline_private.game_announcements (
    id uuid primary key default gen_random_uuid(),
    title text not null check (char_length(title) between 1 and 80),
    body text not null default '' check (char_length(body) <= 500),
    style text not null default 'info' check (style in ('info', 'event', 'warning', 'maintenance')),
    starts_at timestamptz not null default now(),
    ends_at timestamptz not null,
    created_by uuid references auth.users(id) on delete set null,
    created_at timestamptz not null default now(),
    updated_at timestamptz not null default now(),
    check (starts_at < ends_at and ends_at <= starts_at + interval '60 days')
);
create index game_announcements_live_idx on dominonline_private.game_announcements(ends_at desc);

create table dominonline_private.player_messages (
    id uuid primary key default gen_random_uuid(),
    user_id uuid not null references auth.users(id) on delete cascade,
    kind text not null check (kind in ('admin_message', 'coins', 'xp', 'item', 'unlock', 'rename')),
    title text not null check (char_length(title) between 1 and 80),
    body text not null default '' check (char_length(body) <= 500),
    is_read boolean not null default false,
    created_by uuid references auth.users(id) on delete set null,
    created_at timestamptz not null default clock_timestamp()
);
create index player_messages_feed_idx on dominonline_private.player_messages(user_id, created_at desc);

alter table dominonline_private.game_announcements enable row level security;
alter table dominonline_private.player_messages enable row level security;
revoke all on dominonline_private.game_announcements, dominonline_private.player_messages
    from public, anon, authenticated, service_role;

-- ---------- helpers ----------
create function dominonline_private.admin_audit(p_actor uuid, p_action text, p_target text, p_payload jsonb)
returns void language sql security definer set search_path = '' as $$
    insert into dominonline_private.admin_audit_log(actor_id, action, target, payload)
    values (p_actor, p_action, left(coalesce(p_target, '-'), 128), coalesce(p_payload, '{}'::jsonb));
$$;

create function dominonline_private.admin_notify(p_user uuid, p_actor uuid, p_kind text, p_title text, p_body text)
returns void language sql security definer set search_path = '' as $$
    insert into dominonline_private.player_messages(user_id, kind, title, body, created_by)
    values (p_user, p_kind, left(p_title, 80), left(coalesce(p_body, ''), 500), p_actor);
$$;

create function dominonline_private.admin_clean_reason(p_reason text) returns text
language sql immutable set search_path = '' as $$
    select case when char_length(btrim(coalesce(p_reason, ''))) between 3 and 200 then btrim(p_reason) end;
$$;

-- ---------- auditor ----------
create function dominonline_private.admin_dashboard() returns jsonb
language plpgsql stable security definer set search_path = '' as $$
begin
    perform dominonline_private.require_admin();
    return jsonb_build_object(
        'players_total', (select count(*) from public.profiles),
        'players_new_24h', (select count(*) from public.profiles where created_at > now() - interval '24 hours'),
        'online_now', (select count(*) from public.social_presence where last_seen_at > now() - interval '2 minutes'),
        'online_15m', (select count(*) from public.social_presence where last_seen_at > now() - interval '15 minutes'),
        'matches_24h', (select count(*) from dominonline_private.online_match_results where completed_at > now() - interval '24 hours'),
        'computer_matches_24h', (select count(*) from public.match_reward_events where mode = 'vs_computer' and created_at > now() - interval '24 hours'),
        'coins_total', (select coalesce(sum(coins), 0) from public.profiles),
        'open_reports_7d', (select count(*) from public.player_reports where created_at > now() - interval '7 days'),
        'open_fair_play_flags', (select count(*) from dominonline_private.fair_play_flags where status = 'open'),
        'active_bans', (select count(*) from dominonline_private.player_bans where banned_until > now()),
        'active_announcements', (select count(*) from dominonline_private.game_announcements where starts_at <= now() and now() < ends_at),
        'server_time', now());
end;
$$;

create function dominonline_private.admin_get_player(p_user uuid) returns jsonb
language plpgsql stable security definer set search_path = '' as $$
declare
    p public.profiles;
begin
    perform dominonline_private.require_admin();
    select * into p from public.profiles where id = p_user;
    if not found then return jsonb_build_object('error', 'admin_player_not_found'); end if;
    return jsonb_build_object(
        'profile', jsonb_build_object('id', p.id, 'username', p.username, 'display_name', p.display_name,
            'level', p.level, 'xp', p.xp, 'coins', p.coins, 'created_at', p.created_at,
            'last_seen_at', (select s.last_seen_at from public.social_presence s where s.user_id = p.id),
            'is_admin', exists (select 1 from public.user_roles x where x.user_id = p.id and x.role = 'admin'),
            'banned_until', (select b.banned_until from dominonline_private.player_bans b where b.user_id = p.id and b.banned_until > now()),
            'ban_reason', (select b.reason from dominonline_private.player_bans b where b.user_id = p.id and b.banned_until > now())),
        'rating', (select jsonb_build_object('rating', r.rating, 'matches', r.matches, 'wins', r.wins)
            from public.player_ratings r where r.user_id = p.id),
        'inventory', coalesce((select jsonb_agg(jsonb_build_object('item_key', i.item_key, 'display_name', i.display_name,
                'category', i.category, 'quantity', v.quantity, 'source', v.acquisition_source,
                'acquired_at', v.acquired_at, 'expires_at', v.expires_at) order by i.category, i.sort_order, i.item_key)
            from public.player_inventory v join public.cosmetic_items i on i.id = v.item_id where v.user_id = p.id), '[]'::jsonb),
        'coin_tx', coalesce((select jsonb_agg(t.j order by t.created_at desc) from (
            select c.created_at, jsonb_build_object('amount', c.amount, 'source', c.source, 'reference_id', c.reference_id,
                'balance_after', c.balance_after, 'created_at', c.created_at) j
            from public.coin_transactions c where c.user_id = p.id order by c.created_at desc limit 30) t), '[]'::jsonb),
        'xp_tx', coalesce((select jsonb_agg(t.j order by t.created_at desc) from (
            select x.created_at, jsonb_build_object('amount', x.amount, 'source', x.source, 'reference_id', x.reference_id,
                'balance_after', x.balance_after, 'created_at', x.created_at) j
            from public.xp_transactions x where x.user_id = p.id order by x.created_at desc limit 30) t), '[]'::jsonb),
        'matches', coalesce((select jsonb_agg(t.j order by t.created_at desc) from (
            select e.created_at, jsonb_build_object('match_id', e.match_id, 'mode', e.mode,
                'won', e.xp_rule_source in ('online_match_win', 'tournament_win'), 'coins', e.coins_gained,
                'xp', e.xp_gained, 'created_at', e.created_at) j
            from public.match_reward_events e where e.user_id = p.id order by e.created_at desc limit 20) t), '[]'::jsonb),
        'reports_against', coalesce((select jsonb_agg(t.j order by t.created_at desc) from (
            select r.created_at, jsonb_build_object('id', r.id, 'reason', r.reason, 'details', r.details, 'created_at', r.created_at,
                'reporter', r.reporter, 'reporter_name', (select q.username from public.profiles q where q.id = r.reporter)) j
            from public.player_reports r where r.target = p.id order by r.created_at desc limit 20) t), '[]'::jsonb),
        'reports_made_count', (select count(*) from public.player_reports r where r.reporter = p.id),
        'fair_play_flags', coalesce((select jsonb_agg(jsonb_build_object('id', f.id, 'kind', f.kind, 'severity', f.severity,
                'hits', f.hits, 'status', f.status, 'created_at', f.created_at) order by f.created_at desc)
            from dominonline_private.fair_play_flags f where f.user_id = p.id), '[]'::jsonb),
        'club', (select jsonb_build_object('id', c.id, 'name', c.name, 'role', m.role)
            from dominonline_private.club_members m join dominonline_private.clubs c on c.id = m.club_id where m.user_id = p.id));
end;
$$;

create function dominonline_private.admin_list_reports(p_limit integer) returns jsonb
language plpgsql stable security definer set search_path = '' as $$
begin
    perform dominonline_private.require_admin();
    return coalesce((select jsonb_agg(t.j order by t.created_at desc) from (
        select r.created_at, jsonb_build_object('id', r.id, 'reporter', r.reporter,
            'reporter_name', (select q.username from public.profiles q where q.id = r.reporter),
            'target', r.target, 'target_name', (select q.username from public.profiles q where q.id = r.target),
            'reason', r.reason, 'details', r.details, 'created_at', r.created_at,
            'target_report_count', (select count(*) from public.player_reports z where z.target = r.target)) j
        from public.player_reports r order by r.created_at desc limit greatest(1, least(coalesce(p_limit, 50), 200))) t), '[]'::jsonb);
end;
$$;

create function dominonline_private.admin_list_recent_matches(p_limit integer) returns jsonb
language plpgsql stable security definer set search_path = '' as $$
begin
    perform dominonline_private.require_admin();
    return coalesce((select jsonb_agg(t.j order by t.completed_at desc) from (
        select r.completed_at, jsonb_build_object('match_id', r.match_id, 'finished_at', r.completed_at,
            'winner_team', r.winner_team,
            'players', coalesce((select jsonb_agg(jsonb_build_object('user_id', m.user_id, 'team', m.team, 'won', m.won,
                    'name', (select coalesce(q.display_name, q.username) from public.profiles q where q.id = m.user_id)) order by m.team)
                from dominonline_private.online_match_participants m where m.match_id = r.match_id), '[]'::jsonb)) j
        from dominonline_private.online_match_results r order by r.completed_at desc
        limit greatest(1, least(coalesce(p_limit, 50), 200))) t), '[]'::jsonb);
end;
$$;

create function dominonline_private.admin_list_cosmetics() returns jsonb
language plpgsql stable security definer set search_path = '' as $$
begin
    perform dominonline_private.require_admin();
    return coalesce((select jsonb_agg(jsonb_build_object('item_key', i.item_key, 'display_name', i.display_name,
            'category', i.category, 'rarity', i.rarity, 'coin_price', i.coin_price, 'is_active', i.is_active,
            'is_purchasable_with_coins', i.is_purchasable_with_coins, 'required_level', i.required_level,
            'sort_order', i.sort_order, 'is_stackable', i.is_stackable,
            'owners', (select count(*) from public.player_inventory v where v.item_id = i.id))
            order by i.category, i.sort_order, i.item_key)
        from public.cosmetic_items i), '[]'::jsonb);
end;
$$;

create function dominonline_private.admin_get_game_config() returns jsonb
language plpgsql stable security definer set search_path = '' as $$
begin
    perform dominonline_private.require_admin();
    return jsonb_build_object(
        'weekly_cup', (select to_jsonb(w) from dominonline_private.weekly_cup_config w limit 1),
        'fair_play', (select to_jsonb(f) from dominonline_private.fair_play_config f limit 1),
        'seasons', coalesce((select jsonb_agg(jsonb_build_object('season_key', s.season_key, 'title', s.title,
                'subtitle', s.subtitle, 'starts_at', s.starts_at, 'ends_at', s.ends_at, 'claim_until', s.claim_until,
                'is_enabled', s.is_enabled, 'bonus_weekday', s.bonus_weekday, 'bonus_multiplier', s.bonus_multiplier)
                order by s.starts_at)
            from public.season_definitions s), '[]'::jsonb),
        'announcements', coalesce((select jsonb_agg(jsonb_build_object('id', a.id, 'title', a.title, 'body', a.body,
                'style', a.style, 'starts_at', a.starts_at, 'ends_at', a.ends_at,
                'live', a.starts_at <= now() and now() < a.ends_at) order by a.starts_at desc)
            from dominonline_private.game_announcements a where a.ends_at > now() - interval '7 days'), '[]'::jsonb));
end;
$$;

-- ---------- GM writes ----------
create function dominonline_private.admin_adjust_coins(p_user uuid, p_delta bigint, p_reason text) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare
    actor uuid := dominonline_private.require_admin();
    reason text := dominonline_private.admin_clean_reason(p_reason);
    balance bigint;
    tx uuid;
begin
    if p_user is null or p_delta is null or p_delta = 0 or abs(p_delta) > 1000000 then
        return jsonb_build_object('error', 'admin_amount_invalid'); end if;
    if reason is null then return jsonb_build_object('error', 'admin_reason_required'); end if;
    select coins into balance from public.profiles where id = p_user for update;
    if not found then return jsonb_build_object('error', 'admin_player_not_found'); end if;
    if balance + p_delta < 0 then return jsonb_build_object('error', 'admin_balance_negative', 'coins', balance); end if;
    select a.transaction_id, a.coin_balance into tx, balance from dominonline_private.apply_coins(p_user, p_delta,
        case when p_delta > 0 then 'admin_grant' else 'correction' end, 'admin:' || gen_random_uuid()::text) a;
    perform dominonline_private.admin_audit(actor, 'coins', p_user::text,
        jsonb_build_object('delta', p_delta, 'reason', reason, 'balance_after', balance));
    perform dominonline_private.admin_notify(p_user, actor, 'coins',
        case when p_delta > 0 then 'Hədiyyə' else 'Balans düzəlişi' end,
        case when p_delta > 0 then 'Admin sənə ' || p_delta || ' coin verdi. ' || reason
             else 'Balansın düzəldildi: ' || p_delta || ' coin. ' || reason end);
    return jsonb_build_object('ok', true, 'coins', balance, 'transaction_id', tx);
end;
$$;

create function dominonline_private.admin_adjust_xp(p_user uuid, p_delta bigint, p_reason text) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare
    actor uuid := dominonline_private.require_admin();
    reason text := dominonline_private.admin_clean_reason(p_reason);
    current_xp bigint;
    new_xp bigint;
    new_level integer;
begin
    if p_user is null or p_delta is null or p_delta = 0 or abs(p_delta) > 1000000 then
        return jsonb_build_object('error', 'admin_amount_invalid'); end if;
    if reason is null then return jsonb_build_object('error', 'admin_reason_required'); end if;
    select xp into current_xp from public.profiles where id = p_user for update;
    if not found then return jsonb_build_object('error', 'admin_player_not_found'); end if;
    if current_xp + p_delta < 0 then return jsonb_build_object('error', 'admin_balance_negative', 'xp', current_xp); end if;
    select a.total_xp, a.resolved_level into new_xp, new_level
        from dominonline_private.apply_xp(p_user, p_delta, 'admin_grant', 'admin:' || gen_random_uuid()::text) a;
    perform dominonline_private.admin_audit(actor, 'xp', p_user::text,
        jsonb_build_object('delta', p_delta, 'reason', reason, 'xp_after', new_xp));
    perform dominonline_private.admin_notify(p_user, actor, 'xp', 'XP',
        case when p_delta > 0 then 'Admin sənə ' || p_delta || ' XP verdi. ' else 'XP düzəldildi: ' || p_delta || '. ' end || reason);
    return jsonb_build_object('ok', true, 'xp', new_xp, 'level', new_level);
end;
$$;

create function dominonline_private.admin_grant_item(p_user uuid, p_item_key text, p_reason text) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare
    actor uuid := dominonline_private.require_admin();
    reason text := dominonline_private.admin_clean_reason(p_reason);
    item public.cosmetic_items;
    r jsonb;
begin
    if reason is null then return jsonb_build_object('error', 'admin_reason_required'); end if;
    if not exists (select 1 from public.profiles where id = p_user) then return jsonb_build_object('error', 'admin_player_not_found'); end if;
    select * into item from public.cosmetic_items where item_key = p_item_key;
    if not found or p_item_key = 'name_standard' then return jsonb_build_object('error', 'admin_item_not_found'); end if;
    begin
        r := dominonline_private.grant_cosmetic(p_user, p_item_key, 'admin_grant', 'admin:' || gen_random_uuid()::text);
    exception when others then
        return jsonb_build_object('error', 'admin_item_grant_failed', 'detail', sqlerrm);
    end;
    perform dominonline_private.admin_audit(actor, 'grant_item', p_user::text, jsonb_build_object('item', p_item_key, 'reason', reason));
    perform dominonline_private.admin_notify(p_user, actor, 'item', 'Yeni əşya', item.display_name || '. ' || reason);
    return jsonb_build_object('ok', true, 'item_key', p_item_key);
end;
$$;

create function dominonline_private.admin_revoke_item(p_user uuid, p_item_key text, p_reason text) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare
    actor uuid := dominonline_private.require_admin();
    reason text := dominonline_private.admin_clean_reason(p_reason);
    item public.cosmetic_items;
begin
    if reason is null then return jsonb_build_object('error', 'admin_reason_required'); end if;
    select * into item from public.cosmetic_items where item_key = p_item_key;
    if not found then return jsonb_build_object('error', 'admin_item_not_found'); end if;
    if p_item_key = 'name_standard' then return jsonb_build_object('error', 'admin_item_protected'); end if;
    delete from public.player_equipped_cosmetics where user_id = p_user and item_id = item.id;
    delete from public.player_inventory where user_id = p_user and item_id = item.id;
    if not found then return jsonb_build_object('error', 'admin_item_not_owned'); end if;
    perform dominonline_private.admin_audit(actor, 'revoke_item', p_user::text, jsonb_build_object('item', p_item_key, 'reason', reason));
    return jsonb_build_object('ok', true, 'item_key', p_item_key);
end;
$$;

-- Shared body for unlocking every active non-stackable cosmetic for one player.
create function dominonline_private.admin_unlock_cosmetics_body(p_actor uuid, p_user uuid) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare
    item record;
    r jsonb;
    granted integer := 0;
    already integer := 0;
    skipped integer := 0;
begin
    for item in
        select i.item_key from public.cosmetic_items i
        join public.cosmetic_categories c on c.category = i.category and c.is_active
        where i.is_active and not i.is_stackable and i.item_key <> 'name_standard'
        order by i.item_key
    loop
        begin
            r := dominonline_private.grant_cosmetic(p_user, item.item_key, 'admin_grant', 'admin_unlock_all:' || item.item_key);
            if coalesce((r->>'duplicate')::boolean, false) then already := already + 1; else granted := granted + 1; end if;
        exception when others then
            skipped := skipped + 1;
        end;
    end loop;
    perform dominonline_private.admin_audit(p_actor, 'unlock_cosmetics', p_user::text,
        jsonb_build_object('granted', granted, 'already_owned', already, 'skipped', skipped));
    if granted > 0 and p_user <> p_actor then
        perform dominonline_private.admin_notify(p_user, p_actor, 'unlock', 'Hədiyyə', 'Bütün əşyalar açıldı.');
    end if;
    return jsonb_build_object('granted', granted, 'already_owned', already, 'skipped', skipped);
end;
$$;

create or replace function dominonline_private.admin_unlock_all_cosmetics() returns jsonb
language plpgsql security definer set search_path = '' as $$
declare actor uuid := dominonline_private.require_admin();
begin
    return dominonline_private.admin_unlock_cosmetics_body(actor, actor);
end;
$$;

create function dominonline_private.admin_unlock_all_cosmetics_for(p_user uuid) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare actor uuid := dominonline_private.require_admin();
begin
    if not exists (select 1 from public.profiles where id = p_user) then return jsonb_build_object('error', 'admin_player_not_found'); end if;
    return dominonline_private.admin_unlock_cosmetics_body(actor, p_user);
end;
$$;

create function dominonline_private.admin_rename_player(p_user uuid, p_display_name text, p_reason text) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare
    actor uuid := dominonline_private.require_admin();
    reason text := dominonline_private.admin_clean_reason(p_reason);
    clean text := btrim(coalesce(p_display_name, ''));
    old_name text;
begin
    if reason is null then return jsonb_build_object('error', 'admin_reason_required'); end if;
    if char_length(clean) not between 1 and 64 then return jsonb_build_object('error', 'admin_name_invalid'); end if;
    select display_name into old_name from public.profiles where id = p_user for update;
    if not found then return jsonb_build_object('error', 'admin_player_not_found'); end if;
    update public.profiles set display_name = clean where id = p_user;
    perform dominonline_private.admin_audit(actor, 'rename', p_user::text,
        jsonb_build_object('from', old_name, 'to', clean, 'reason', reason));
    perform dominonline_private.admin_notify(p_user, actor, 'rename', 'Adın dəyişdirildi', clean || '. ' || reason);
    return jsonb_build_object('ok', true, 'display_name', clean);
end;
$$;

create function dominonline_private.admin_set_admin(p_user uuid, p_is_admin boolean) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare actor uuid := dominonline_private.require_admin();
begin
    if p_user is null or p_is_admin is null then return jsonb_build_object('error', 'admin_invalid_request'); end if;
    if p_user = actor and not p_is_admin then return jsonb_build_object('error', 'admin_self_demote'); end if;
    if not exists (select 1 from public.profiles where id = p_user) then return jsonb_build_object('error', 'admin_player_not_found'); end if;
    insert into public.user_roles(user_id, role) values (p_user, case when p_is_admin then 'admin' else 'player' end)
    on conflict (user_id) do update set role = excluded.role, updated_at = now();
    perform dominonline_private.admin_audit(actor, 'role', p_user::text, jsonb_build_object('is_admin', p_is_admin));
    return jsonb_build_object('ok', true, 'is_admin', p_is_admin);
end;
$$;

create function dominonline_private.admin_send_message(p_user uuid, p_title text, p_body text) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare
    actor uuid := dominonline_private.require_admin();
    t text := btrim(coalesce(p_title, ''));
    b text := btrim(coalesce(p_body, ''));
begin
    if char_length(t) not between 1 and 80 or char_length(b) > 500 then return jsonb_build_object('error', 'admin_text_invalid'); end if;
    if not exists (select 1 from public.profiles where id = p_user) then return jsonb_build_object('error', 'admin_player_not_found'); end if;
    perform dominonline_private.admin_notify(p_user, actor, 'admin_message', t, b);
    perform dominonline_private.admin_audit(actor, 'message', p_user::text, jsonb_build_object('title', t, 'body', b));
    return jsonb_build_object('ok', true);
end;
$$;

create function dominonline_private.admin_upsert_announcement(p_id uuid, p_title text, p_body text, p_style text,
    p_starts_at timestamptz, p_ends_at timestamptz) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare
    actor uuid := dominonline_private.require_admin();
    t text := btrim(coalesce(p_title, ''));
    b text := btrim(coalesce(p_body, ''));
    s timestamptz := coalesce(p_starts_at, now());
    written uuid;
begin
    if char_length(t) not between 1 and 80 or char_length(b) > 500 then return jsonb_build_object('error', 'admin_text_invalid'); end if;
    if coalesce(p_style, '') not in ('info', 'event', 'warning', 'maintenance') then return jsonb_build_object('error', 'admin_style_invalid'); end if;
    if p_ends_at is null or p_ends_at <= s or p_ends_at > s + interval '60 days' or p_ends_at <= now() then
        return jsonb_build_object('error', 'admin_dates_invalid'); end if;
    if p_id is null then
        insert into dominonline_private.game_announcements(title, body, style, starts_at, ends_at, created_by)
        values (t, b, p_style, s, p_ends_at, actor) returning id into written;
    else
        update dominonline_private.game_announcements set title = t, body = b, style = p_style, starts_at = s,
            ends_at = p_ends_at, updated_at = now() where id = p_id returning id into written;
        if written is null then return jsonb_build_object('error', 'admin_announcement_not_found'); end if;
    end if;
    perform dominonline_private.admin_audit(actor, 'announcement', written::text,
        jsonb_build_object('title', t, 'style', p_style, 'starts_at', s, 'ends_at', p_ends_at));
    return jsonb_build_object('ok', true, 'id', written);
end;
$$;

create function dominonline_private.admin_end_announcement(p_id uuid) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare actor uuid := dominonline_private.require_admin();
begin
    -- starts_at is pulled back with ends_at so the starts_at < ends_at check holds for future announcements too.
    update dominonline_private.game_announcements
        set starts_at = least(starts_at, now() - interval '1 second'), ends_at = now(), updated_at = now()
        where id = p_id and ends_at > now();
    if not found then return jsonb_build_object('error', 'admin_announcement_not_found'); end if;
    perform dominonline_private.admin_audit(actor, 'announcement', p_id::text, jsonb_build_object('ended', true));
    return jsonb_build_object('ok', true);
end;
$$;

create function dominonline_private.admin_update_cosmetic(p_item_key text, p_patch jsonb) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare
    actor uuid := dominonline_private.require_admin();
    item public.cosmetic_items;
    k text;
begin
    if p_patch is null or jsonb_typeof(p_patch) <> 'object' or p_patch = '{}'::jsonb then
        return jsonb_build_object('error', 'admin_patch_invalid'); end if;
    for k in select jsonb_object_keys(p_patch) loop
        if k not in ('coin_price', 'is_active', 'is_purchasable_with_coins', 'required_level', 'sort_order', 'display_name') then
            return jsonb_build_object('error', 'admin_patch_invalid', 'key', k); end if;
    end loop;
    select * into item from public.cosmetic_items where item_key = p_item_key for update;
    if not found then return jsonb_build_object('error', 'admin_item_not_found'); end if;
    begin
        if p_patch ? 'coin_price' then
            if jsonb_typeof(p_patch->'coin_price') = 'null' then item.coin_price := null;
            else item.coin_price := (p_patch->>'coin_price')::bigint; end if;
            if item.coin_price is not null and item.coin_price not between 0 and 10000000 then
                return jsonb_build_object('error', 'admin_patch_invalid', 'key', 'coin_price'); end if;
        end if;
        if p_patch ? 'is_active' then item.is_active := (p_patch->>'is_active')::boolean; end if;
        if p_patch ? 'is_purchasable_with_coins' then item.is_purchasable_with_coins := (p_patch->>'is_purchasable_with_coins')::boolean; end if;
        if p_patch ? 'required_level' then item.required_level := (p_patch->>'required_level')::integer;
            if item.required_level not between 1 and 200 then return jsonb_build_object('error', 'admin_patch_invalid', 'key', 'required_level'); end if;
        end if;
        if p_patch ? 'sort_order' then item.sort_order := (p_patch->>'sort_order')::integer; end if;
        if p_patch ? 'display_name' then item.display_name := btrim(p_patch->>'display_name');
            if char_length(coalesce(item.display_name, '')) not between 1 and 100 then
                return jsonb_build_object('error', 'admin_patch_invalid', 'key', 'display_name'); end if;
        end if;
        if item.is_active is null or item.is_purchasable_with_coins is null or item.sort_order is null then
            return jsonb_build_object('error', 'admin_patch_invalid'); end if;
        update public.cosmetic_items set coin_price = item.coin_price, is_active = item.is_active,
            is_purchasable_with_coins = item.is_purchasable_with_coins, required_level = item.required_level,
            sort_order = item.sort_order, display_name = item.display_name
        where id = item.id;
    exception when others then
        return jsonb_build_object('error', 'admin_patch_rejected', 'detail', sqlerrm);
    end;
    perform dominonline_private.admin_audit(actor, 'cosmetic', p_item_key, p_patch);
    return jsonb_build_object('ok', true, 'item_key', p_item_key);
end;
$$;

create function dominonline_private.admin_set_weekly_cup(p_enabled boolean) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare actor uuid := dominonline_private.require_admin();
begin
    if p_enabled is null then return jsonb_build_object('error', 'admin_invalid_request'); end if;
    update dominonline_private.weekly_cup_config set enabled = p_enabled, updated_at = now();
    perform dominonline_private.admin_audit(actor, 'config', 'weekly_cup', jsonb_build_object('enabled', p_enabled));
    return jsonb_build_object('ok', true, 'enabled', p_enabled);
end;
$$;

create function dominonline_private.admin_update_season(p_season_key text, p_patch jsonb) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare
    actor uuid := dominonline_private.require_admin();
    s public.season_definitions;
    k text;
begin
    if p_patch is null or jsonb_typeof(p_patch) <> 'object' or p_patch = '{}'::jsonb then
        return jsonb_build_object('error', 'admin_patch_invalid'); end if;
    for k in select jsonb_object_keys(p_patch) loop
        if k not in ('title', 'subtitle', 'starts_at', 'ends_at', 'claim_until', 'is_enabled', 'bonus_weekday', 'bonus_multiplier') then
            return jsonb_build_object('error', 'admin_patch_invalid', 'key', k); end if;
    end loop;
    select * into s from public.season_definitions where season_key = p_season_key for update;
    if not found then return jsonb_build_object('error', 'admin_season_not_found'); end if;
    begin
        if p_patch ? 'title' then s.title := btrim(p_patch->>'title'); end if;
        if p_patch ? 'subtitle' then s.subtitle := nullif(btrim(coalesce(p_patch->>'subtitle', '')), ''); end if;
        if p_patch ? 'starts_at' then s.starts_at := (p_patch->>'starts_at')::timestamptz; end if;
        if p_patch ? 'ends_at' then s.ends_at := (p_patch->>'ends_at')::timestamptz; end if;
        if p_patch ? 'claim_until' then s.claim_until := (p_patch->>'claim_until')::timestamptz; end if;
        if p_patch ? 'is_enabled' then s.is_enabled := (p_patch->>'is_enabled')::boolean; end if;
        if p_patch ? 'bonus_weekday' then s.bonus_weekday := (p_patch->>'bonus_weekday')::smallint; end if;
        if p_patch ? 'bonus_multiplier' then s.bonus_multiplier := (p_patch->>'bonus_multiplier')::smallint; end if;
        update public.season_definitions set title = s.title, subtitle = s.subtitle, starts_at = s.starts_at,
            ends_at = s.ends_at, claim_until = s.claim_until, is_enabled = s.is_enabled,
            bonus_weekday = s.bonus_weekday, bonus_multiplier = s.bonus_multiplier
        where season_key = p_season_key;
    exception when others then
        return jsonb_build_object('error', 'admin_patch_rejected', 'detail', sqlerrm);
    end;
    perform dominonline_private.admin_audit(actor, 'season', p_season_key, p_patch);
    return jsonb_build_object('ok', true, 'season_key', p_season_key);
end;
$$;

create function dominonline_private.admin_resolve_report(p_report uuid, p_note text) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare
    actor uuid := dominonline_private.require_admin();
    r public.player_reports;
begin
    delete from public.player_reports where id = p_report returning * into r;
    if r.id is null then return jsonb_build_object('error', 'admin_report_not_found'); end if;
    perform dominonline_private.admin_audit(actor, 'report', r.target::text, jsonb_build_object('reporter', r.reporter,
        'reason', r.reason, 'details', r.details, 'reported_at', r.created_at, 'note', left(btrim(coalesce(p_note, '')), 200)));
    return jsonb_build_object('ok', true);
end;
$$;

-- ---------- player side ----------
create function dominonline_private.get_announcements() returns jsonb
language sql stable security definer set search_path = '' as $$
    select coalesce((select jsonb_agg(t.j order by t.starts_at desc) from (
        select a.starts_at, jsonb_build_object('id', a.id, 'title', a.title, 'body', a.body, 'style', a.style,
            'starts_at', a.starts_at, 'ends_at', a.ends_at) j
        from dominonline_private.game_announcements a
        where a.starts_at <= now() and now() < a.ends_at order by a.starts_at desc limit 5) t), '[]'::jsonb);
$$;

create function dominonline_private.get_my_messages(p_limit integer) returns jsonb
language plpgsql stable security definer set search_path = '' as $$
declare caller uuid := auth.uid();
begin
    if caller is null then raise exception using errcode = '42501', message = 'Authentication required'; end if;
    return jsonb_build_object(
        'unread', (select count(*) from dominonline_private.player_messages m where m.user_id = caller and not m.is_read),
        'messages', coalesce((select jsonb_agg(t.j order by t.created_at desc) from (
            select m.created_at, jsonb_build_object('id', m.id, 'kind', m.kind, 'title', m.title, 'body', m.body,
                'created_at', m.created_at, 'is_read', m.is_read) j
            from dominonline_private.player_messages m where m.user_id = caller
            order by m.created_at desc limit greatest(1, least(coalesce(p_limit, 20), 50))) t), '[]'::jsonb));
end;
$$;

create function dominonline_private.mark_my_messages_read() returns jsonb
language plpgsql security definer set search_path = '' as $$
declare caller uuid := auth.uid(); n integer;
begin
    if caller is null then raise exception using errcode = '42501', message = 'Authentication required'; end if;
    update dominonline_private.player_messages set is_read = true where user_id = caller and not is_read;
    get diagnostics n = row_count;
    return jsonb_build_object('marked', n);
end;
$$;

-- ---------- public wrappers ----------
create function public.admin_dashboard() returns jsonb
language sql stable security invoker set search_path = '' as $$ select dominonline_private.admin_dashboard(); $$;
create function public.admin_get_player(p_user uuid) returns jsonb
language sql stable security invoker set search_path = '' as $$ select dominonline_private.admin_get_player(p_user); $$;
create function public.admin_list_reports(p_limit integer default 50) returns jsonb
language sql stable security invoker set search_path = '' as $$ select dominonline_private.admin_list_reports(p_limit); $$;
create function public.admin_list_recent_matches(p_limit integer default 50) returns jsonb
language sql stable security invoker set search_path = '' as $$ select dominonline_private.admin_list_recent_matches(p_limit); $$;
create function public.admin_list_cosmetics() returns jsonb
language sql stable security invoker set search_path = '' as $$ select dominonline_private.admin_list_cosmetics(); $$;
create function public.admin_get_game_config() returns jsonb
language sql stable security invoker set search_path = '' as $$ select dominonline_private.admin_get_game_config(); $$;
create function public.admin_adjust_coins(p_user uuid, p_delta bigint, p_reason text) returns jsonb
language sql security invoker set search_path = '' as $$ select dominonline_private.admin_adjust_coins(p_user, p_delta, p_reason); $$;
create function public.admin_adjust_xp(p_user uuid, p_delta bigint, p_reason text) returns jsonb
language sql security invoker set search_path = '' as $$ select dominonline_private.admin_adjust_xp(p_user, p_delta, p_reason); $$;
create function public.admin_grant_item(p_user uuid, p_item_key text, p_reason text) returns jsonb
language sql security invoker set search_path = '' as $$ select dominonline_private.admin_grant_item(p_user, p_item_key, p_reason); $$;
create function public.admin_revoke_item(p_user uuid, p_item_key text, p_reason text) returns jsonb
language sql security invoker set search_path = '' as $$ select dominonline_private.admin_revoke_item(p_user, p_item_key, p_reason); $$;
create function public.admin_unlock_all_cosmetics_for(p_user uuid) returns jsonb
language sql security invoker set search_path = '' as $$ select dominonline_private.admin_unlock_all_cosmetics_for(p_user); $$;
create function public.admin_rename_player(p_user uuid, p_display_name text, p_reason text) returns jsonb
language sql security invoker set search_path = '' as $$ select dominonline_private.admin_rename_player(p_user, p_display_name, p_reason); $$;
create function public.admin_set_admin(p_user uuid, p_is_admin boolean) returns jsonb
language sql security invoker set search_path = '' as $$ select dominonline_private.admin_set_admin(p_user, p_is_admin); $$;
create function public.admin_send_message(p_user uuid, p_title text, p_body text) returns jsonb
language sql security invoker set search_path = '' as $$ select dominonline_private.admin_send_message(p_user, p_title, p_body); $$;
create function public.admin_upsert_announcement(p_id uuid, p_title text, p_body text, p_style text,
    p_starts_at timestamptz, p_ends_at timestamptz) returns jsonb
language sql security invoker set search_path = '' as $$
    select dominonline_private.admin_upsert_announcement(p_id, p_title, p_body, p_style, p_starts_at, p_ends_at); $$;
create function public.admin_end_announcement(p_id uuid) returns jsonb
language sql security invoker set search_path = '' as $$ select dominonline_private.admin_end_announcement(p_id); $$;
create function public.admin_update_cosmetic(p_item_key text, p_patch jsonb) returns jsonb
language sql security invoker set search_path = '' as $$ select dominonline_private.admin_update_cosmetic(p_item_key, p_patch); $$;
create function public.admin_set_weekly_cup(p_enabled boolean) returns jsonb
language sql security invoker set search_path = '' as $$ select dominonline_private.admin_set_weekly_cup(p_enabled); $$;
create function public.admin_update_season(p_season_key text, p_patch jsonb) returns jsonb
language sql security invoker set search_path = '' as $$ select dominonline_private.admin_update_season(p_season_key, p_patch); $$;
create function public.admin_resolve_report(p_report uuid, p_note text default null) returns jsonb
language sql security invoker set search_path = '' as $$ select dominonline_private.admin_resolve_report(p_report, p_note); $$;
create function public.get_announcements() returns jsonb
language sql stable security invoker set search_path = '' as $$ select dominonline_private.get_announcements(); $$;
create function public.get_my_messages(p_limit integer default 20) returns jsonb
language sql stable security invoker set search_path = '' as $$ select dominonline_private.get_my_messages(p_limit); $$;
create function public.mark_my_messages_read() returns jsonb
language sql security invoker set search_path = '' as $$ select dominonline_private.mark_my_messages_read(); $$;

-- ---------- privileges ----------
revoke all on function
    dominonline_private.admin_audit(uuid, text, text, jsonb), dominonline_private.admin_notify(uuid, uuid, text, text, text),
    dominonline_private.admin_clean_reason(text), dominonline_private.admin_unlock_cosmetics_body(uuid, uuid)
    from public, anon, authenticated, service_role;

revoke all on function
    dominonline_private.admin_dashboard(), dominonline_private.admin_get_player(uuid), dominonline_private.admin_list_reports(integer),
    dominonline_private.admin_list_recent_matches(integer), dominonline_private.admin_list_cosmetics(),
    dominonline_private.admin_get_game_config(), dominonline_private.admin_adjust_coins(uuid, bigint, text),
    dominonline_private.admin_adjust_xp(uuid, bigint, text), dominonline_private.admin_grant_item(uuid, text, text),
    dominonline_private.admin_revoke_item(uuid, text, text), dominonline_private.admin_unlock_all_cosmetics_for(uuid),
    dominonline_private.admin_rename_player(uuid, text, text), dominonline_private.admin_set_admin(uuid, boolean),
    dominonline_private.admin_send_message(uuid, text, text),
    dominonline_private.admin_upsert_announcement(uuid, text, text, text, timestamptz, timestamptz),
    dominonline_private.admin_end_announcement(uuid), dominonline_private.admin_update_cosmetic(text, jsonb),
    dominonline_private.admin_set_weekly_cup(boolean), dominonline_private.admin_update_season(text, jsonb),
    dominonline_private.admin_resolve_report(uuid, text), dominonline_private.get_announcements(),
    dominonline_private.get_my_messages(integer), dominonline_private.mark_my_messages_read(),
    public.admin_dashboard(), public.admin_get_player(uuid), public.admin_list_reports(integer),
    public.admin_list_recent_matches(integer), public.admin_list_cosmetics(), public.admin_get_game_config(),
    public.admin_adjust_coins(uuid, bigint, text), public.admin_adjust_xp(uuid, bigint, text),
    public.admin_grant_item(uuid, text, text), public.admin_revoke_item(uuid, text, text),
    public.admin_unlock_all_cosmetics_for(uuid), public.admin_rename_player(uuid, text, text),
    public.admin_set_admin(uuid, boolean), public.admin_send_message(uuid, text, text),
    public.admin_upsert_announcement(uuid, text, text, text, timestamptz, timestamptz), public.admin_end_announcement(uuid),
    public.admin_update_cosmetic(text, jsonb), public.admin_set_weekly_cup(boolean), public.admin_update_season(text, jsonb),
    public.admin_resolve_report(uuid, text), public.get_announcements(), public.get_my_messages(integer),
    public.mark_my_messages_read()
    from public, anon, authenticated, service_role;

-- Admin + own-message functions: signed-in users only (the private bodies re-check the role / caller).
grant execute on function
    dominonline_private.admin_dashboard(), dominonline_private.admin_get_player(uuid), dominonline_private.admin_list_reports(integer),
    dominonline_private.admin_list_recent_matches(integer), dominonline_private.admin_list_cosmetics(),
    dominonline_private.admin_get_game_config(), dominonline_private.admin_adjust_coins(uuid, bigint, text),
    dominonline_private.admin_adjust_xp(uuid, bigint, text), dominonline_private.admin_grant_item(uuid, text, text),
    dominonline_private.admin_revoke_item(uuid, text, text), dominonline_private.admin_unlock_all_cosmetics_for(uuid),
    dominonline_private.admin_rename_player(uuid, text, text), dominonline_private.admin_set_admin(uuid, boolean),
    dominonline_private.admin_send_message(uuid, text, text),
    dominonline_private.admin_upsert_announcement(uuid, text, text, text, timestamptz, timestamptz),
    dominonline_private.admin_end_announcement(uuid), dominonline_private.admin_update_cosmetic(text, jsonb),
    dominonline_private.admin_set_weekly_cup(boolean), dominonline_private.admin_update_season(text, jsonb),
    dominonline_private.admin_resolve_report(uuid, text),
    dominonline_private.get_my_messages(integer), dominonline_private.mark_my_messages_read(),
    public.admin_dashboard(), public.admin_get_player(uuid), public.admin_list_reports(integer),
    public.admin_list_recent_matches(integer), public.admin_list_cosmetics(), public.admin_get_game_config(),
    public.admin_adjust_coins(uuid, bigint, text), public.admin_adjust_xp(uuid, bigint, text),
    public.admin_grant_item(uuid, text, text), public.admin_revoke_item(uuid, text, text),
    public.admin_unlock_all_cosmetics_for(uuid), public.admin_rename_player(uuid, text, text),
    public.admin_set_admin(uuid, boolean), public.admin_send_message(uuid, text, text),
    public.admin_upsert_announcement(uuid, text, text, text, timestamptz, timestamptz), public.admin_end_announcement(uuid),
    public.admin_update_cosmetic(text, jsonb), public.admin_set_weekly_cup(boolean), public.admin_update_season(text, jsonb),
    public.admin_resolve_report(uuid, text), public.get_my_messages(integer), public.mark_my_messages_read()
    to authenticated;

-- Announcements are public (guests see the banner too).
grant execute on function dominonline_private.get_announcements(), public.get_announcements() to anon, authenticated;
