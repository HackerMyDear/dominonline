-- Admin: unlock every active cosmetic for the calling admin (owner request 2026-12-02: the admin profile must be
-- able to try every shop / season item without buying it). Admin-only, the caller's own account only, idempotent
-- (one acquisition reference per item), and written to the admin audit log. Coins never move.

alter table dominonline_private.admin_audit_log drop constraint admin_audit_log_action_check;
alter table dominonline_private.admin_audit_log add constraint admin_audit_log_action_check
    check (action in ('ban', 'unban', 'coin_rule', 'xp_rule', 'unlock_cosmetics'));

create function dominonline_private.admin_unlock_all_cosmetics() returns jsonb
language plpgsql security definer set search_path = '' as $$
declare
    actor uuid := dominonline_private.require_admin();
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
            r := dominonline_private.grant_cosmetic(actor, item.item_key, 'admin_grant', 'admin_unlock_all:' || item.item_key);
            if coalesce((r->>'duplicate')::boolean, false) then already := already + 1; else granted := granted + 1; end if;
        exception when others then
            skipped := skipped + 1;
        end;
    end loop;
    insert into dominonline_private.admin_audit_log(actor_id, action, target, payload)
    values (actor, 'unlock_cosmetics', actor::text,
        jsonb_build_object('granted', granted, 'already_owned', already, 'skipped', skipped));
    return jsonb_build_object('granted', granted, 'already_owned', already, 'skipped', skipped);
end;
$$;

create function public.admin_unlock_all_cosmetics() returns jsonb
language sql security invoker set search_path = '' as $$ select dominonline_private.admin_unlock_all_cosmetics(); $$;

revoke all on function dominonline_private.admin_unlock_all_cosmetics(), public.admin_unlock_all_cosmetics()
    from public, anon, authenticated, service_role;
grant execute on function dominonline_private.admin_unlock_all_cosmetics() to authenticated;
grant execute on function public.admin_unlock_all_cosmetics() to authenticated;
