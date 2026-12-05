begin;
create table dominonline_private.display_name_changes (
    player_id uuid not null references public.profiles(id) on delete cascade,
    changed_at timestamptz not null default clock_timestamp()
);
create index display_name_changes_player_time on dominonline_private.display_name_changes(player_id, changed_at);
alter table dominonline_private.display_name_changes enable row level security;
revoke all on table dominonline_private.display_name_changes from public, anon, authenticated;
-- All client renames must use the validated, rate-limited RPC.
revoke update (display_name) on public.profiles from authenticated;
create function dominonline_private.set_my_display_name(new_name text) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.social_caller();
    clean_name text := btrim(new_name);
    cutoff timestamptz;
begin
    if caller is null then return jsonb_build_object('error','auth_required'); end if;
    if clean_name is null or char_length(clean_name) not between 1 and 64
       or new_name ~ '[[:cntrl:]]' then
        return jsonb_build_object('error','name_invalid');
    end if;
    -- Serialize requests per player before reading the budget.
    perform 1 from public.profiles where id=caller for update;
    if not found then return jsonb_build_object('error','auth_required'); end if;
    cutoff := clock_timestamp() - interval '24 hours';
    delete from dominonline_private.display_name_changes where player_id=caller and changed_at <= cutoff;
    if (select count(*) from dominonline_private.display_name_changes where player_id=caller) >= 3 then
        return jsonb_build_object('error','name_rate_limited');
    end if;
    update public.profiles set display_name=clean_name where id=caller;
    insert into dominonline_private.display_name_changes(player_id) values (caller);
    return jsonb_build_object('display_name',clean_name);
end $$;
create function public.set_my_display_name(new_name text) returns jsonb
language sql security definer set search_path = '' as $$
    select dominonline_private.set_my_display_name(new_name);
$$;
revoke all on function dominonline_private.set_my_display_name(text), public.set_my_display_name(text)
    from public, anon, authenticated;
grant execute on function public.set_my_display_name(text) to authenticated;
notify pgrst, 'reload schema';
commit;
