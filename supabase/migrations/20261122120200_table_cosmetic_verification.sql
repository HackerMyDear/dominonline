-- Audit 2026-11-22 (2.3): the Worker showed any table prop a client named and relayed any
-- table_gift receipt UUID without checking that it was paid for.
-- Two read-only checks for the Worker (service role only). PostgREST exposes only the public
-- schema, so each private function has a thin public wrapper with the same arguments:
--   POST /rest/v1/rpc/verify_table_props  {"p_user": uuid, "p_keys": text[]}  -> text[]
--   POST /rest/v1/rpc/verify_table_gift   {"p_sender": uuid, "p_event": uuid, "p_item_key": text} -> boolean
begin;

-- Returns the subset of p_keys the player currently owns (inventory row present and not
-- expired, item active), in input order without duplicates. Unknown or unowned keys are
-- dropped; the Worker shows an empty slot for them. NULL input gives an empty array.
create function dominonline_private.verify_table_props(p_user uuid, p_keys text[])
returns text[] language sql stable security definer set search_path = '' as $$
    select coalesce(array_agg(k.key order by k.first_pos), '{}'::text[])
    from (select x.key, min(x.pos) as first_pos
          from unnest(coalesce(p_keys[1:16], '{}'::text[])) with ordinality as x(key, pos)
          where x.key is not null
          group by x.key) k
    where p_user is not null and exists (
        select 1 from public.player_inventory inv
        join public.cosmetic_items item on item.id = inv.item_id
        where inv.user_id = p_user and item.item_key = k.key and item.is_active
          and (inv.expires_at is null or inv.expires_at > now()));
$$;

-- True when p_event is a paid table-drink receipt (send_table_gift's "id") from p_sender
-- for p_item_key. Receipts are immutable once written, so a true answer never changes.
create function dominonline_private.verify_table_gift(p_sender uuid, p_event uuid, p_item_key text)
returns boolean language sql stable security definer set search_path = '' as $$
    select exists (
        select 1 from dominonline_private.social_table_gifts g
        where g.id = p_event and g.from_user = p_sender and g.item_key = p_item_key);
$$;

create function public.verify_table_props(p_user uuid, p_keys text[]) returns text[]
language sql stable security invoker set search_path = '' as $$
    select dominonline_private.verify_table_props(p_user, p_keys);
$$;
create function public.verify_table_gift(p_sender uuid, p_event uuid, p_item_key text) returns boolean
language sql stable security invoker set search_path = '' as $$
    select dominonline_private.verify_table_gift(p_sender, p_event, p_item_key);
$$;

revoke all on function dominonline_private.verify_table_props(uuid, text[]), dominonline_private.verify_table_gift(uuid, uuid, text),
    public.verify_table_props(uuid, text[]), public.verify_table_gift(uuid, uuid, text)
    from public, anon, authenticated, service_role;
grant execute on function dominonline_private.verify_table_props(uuid, text[]), dominonline_private.verify_table_gift(uuid, uuid, text),
    public.verify_table_props(uuid, text[]), public.verify_table_gift(uuid, uuid, text)
    to service_role;
notify pgrst, 'reload schema';
commit;
