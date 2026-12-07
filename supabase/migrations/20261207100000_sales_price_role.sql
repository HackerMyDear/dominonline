-- Sales specialist role (owner request 2026-12-07): a "sales" user may correct shop prices (coin_price) and
-- nothing else. Admins grant / remove the role from the player card. Every price change is audited with the
-- old and new price; the admin journal shows who changed what.

alter table public.user_roles drop constraint user_roles_role_check;
alter table public.user_roles add constraint user_roles_role_check check (role in ('player', 'admin', 'sales'));

alter table dominonline_private.admin_audit_log drop constraint admin_audit_log_action_check;
alter table dominonline_private.admin_audit_log add constraint admin_audit_log_action_check
    check (action in ('ban', 'unban', 'coin_rule', 'xp_rule', 'unlock_cosmetics', 'coins', 'xp', 'grant_item',
        'revoke_item', 'rename', 'role', 'message', 'announcement', 'cosmetic', 'config', 'season', 'report', 'price'));

-- Admins keep full rights; sales users get only the price functions below.
create function dominonline_private.require_price_editor() returns uuid
language plpgsql stable security definer set search_path = '' as $$
begin
    if auth.uid() is null or not exists (select 1 from public.user_roles r
            where r.user_id = auth.uid() and r.role in ('admin', 'sales')) then
        raise exception using errcode = '42501', message = 'price_editor_required';
    end if;
    return auth.uid();
end;
$$;

create function dominonline_private.sales_list_prices() returns jsonb
language plpgsql stable security definer set search_path = '' as $$
begin
    perform dominonline_private.require_price_editor();
    return coalesce((select jsonb_agg(jsonb_build_object('item_key', i.item_key, 'display_name', i.display_name,
            'category', i.category, 'rarity', i.rarity, 'coin_price', i.coin_price, 'is_active', i.is_active,
            'is_purchasable_with_coins', i.is_purchasable_with_coins)
            order by i.category, i.sort_order, i.item_key)
        from public.cosmetic_items i), '[]'::jsonb);
end;
$$;

create function dominonline_private.sales_set_price(p_item_key text, p_coin_price bigint) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare
    actor uuid := dominonline_private.require_price_editor();
    old_price bigint;
begin
    if p_coin_price is null or p_coin_price not between 0 and 10000000 then
        return jsonb_build_object('error', 'price_invalid'); end if;
    select coin_price into old_price from public.cosmetic_items where item_key = p_item_key for update;
    if not found then return jsonb_build_object('error', 'admin_item_not_found'); end if;
    if old_price is not distinct from p_coin_price then
        return jsonb_build_object('ok', true, 'item_key', p_item_key, 'coin_price', p_coin_price); end if;
    update public.cosmetic_items set coin_price = p_coin_price where item_key = p_item_key;
    perform dominonline_private.admin_audit(actor, 'price', p_item_key,
        jsonb_build_object('old_price', old_price, 'new_price', p_coin_price));
    return jsonb_build_object('ok', true, 'item_key', p_item_key, 'coin_price', p_coin_price, 'old_price', old_price);
end;
$$;

-- Admin-only: give or take the sales role. Admins are never turned into sales users by this switch.
create function dominonline_private.admin_set_sales(p_user uuid, p_is_sales boolean) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare
    actor uuid := dominonline_private.require_admin();
    prev_role text;
begin
    if p_user is null or p_is_sales is null then return jsonb_build_object('error', 'admin_invalid_request'); end if;
    if not exists (select 1 from public.profiles where id = p_user) then return jsonb_build_object('error', 'admin_player_not_found'); end if;
    select role into prev_role from public.user_roles where user_id = p_user;
    if prev_role = 'admin' then return jsonb_build_object('error', 'admin_target_is_admin'); end if;
    if p_is_sales then
        insert into public.user_roles(user_id, role) values (p_user, 'sales')
        on conflict (user_id) do update set role = 'sales', updated_at = now();
    elsif prev_role = 'sales' then
        update public.user_roles set role = 'player', updated_at = now() where user_id = p_user;
    end if;
    perform dominonline_private.admin_audit(actor, 'role', p_user::text, jsonb_build_object('is_sales', p_is_sales));
    return jsonb_build_object('ok', true, 'is_sales', p_is_sales);
end;
$$;

create function dominonline_private.admin_get_role(p_user uuid) returns text
language plpgsql stable security definer set search_path = '' as $$
begin
    perform dominonline_private.require_admin();
    return coalesce((select r.role from public.user_roles r where r.user_id = p_user), 'player');
end;
$$;

create function public.sales_list_prices() returns jsonb
language sql stable security invoker set search_path = '' as $$ select dominonline_private.sales_list_prices(); $$;
create function public.sales_set_price(p_item_key text, p_coin_price bigint) returns jsonb
language sql security invoker set search_path = '' as $$ select dominonline_private.sales_set_price(p_item_key, p_coin_price); $$;
create function public.admin_set_sales(p_user uuid, p_is_sales boolean) returns jsonb
language sql security invoker set search_path = '' as $$ select dominonline_private.admin_set_sales(p_user, p_is_sales); $$;
create function public.admin_get_role(p_user uuid) returns text
language sql stable security invoker set search_path = '' as $$ select dominonline_private.admin_get_role(p_user); $$;

revoke all on function
    dominonline_private.require_price_editor(), dominonline_private.sales_list_prices(),
    dominonline_private.sales_set_price(text, bigint), dominonline_private.admin_set_sales(uuid, boolean),
    dominonline_private.admin_get_role(uuid),
    public.sales_list_prices(), public.sales_set_price(text, bigint), public.admin_set_sales(uuid, boolean),
    public.admin_get_role(uuid)
    from public, anon, authenticated, service_role;
grant execute on function
    dominonline_private.sales_list_prices(), dominonline_private.sales_set_price(text, bigint),
    dominonline_private.admin_set_sales(uuid, boolean), dominonline_private.admin_get_role(uuid),
    public.sales_list_prices(), public.sales_set_price(text, bigint), public.admin_set_sales(uuid, boolean),
    public.admin_get_role(uuid)
    to authenticated;
