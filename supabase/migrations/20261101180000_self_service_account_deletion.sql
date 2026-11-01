-- Self-service account deletion (Google Play account deletion policy).
-- Called from the game (Settings > Account) and from the public web deletion page.
-- Every user-owned row references auth.users or public.profiles with on delete cascade / set null,
-- so deleting the auth user removes profile, progression, coins, cosmetics, gifts, rooms and
-- tournament entries; tournament audit rows keep the action with the actor set to null.
begin;

create or replace function public.delete_my_account(confirmation text)
returns jsonb
language plpgsql
security definer
set search_path = ''
as $$
declare
    caller uuid := auth.uid();
begin
    if caller is null then
        raise exception 'not_authenticated' using errcode = '28000';
    end if;
    if confirmation is distinct from 'DELETE_MY_ACCOUNT' then
        raise exception 'confirmation_required' using errcode = '22023';
    end if;
    -- Operators are removed by another admin, so the project never loses its last admin by a mis-tap.
    if exists (select 1 from public.user_roles where user_id = caller and role = 'admin') then
        raise exception 'admin_account' using errcode = '42501';
    end if;
    delete from auth.users where id = caller;
    return jsonb_build_object('deleted', true);
end;
$$;

revoke all on function public.delete_my_account(text) from public, anon;
grant execute on function public.delete_my_account(text) to authenticated;

commit;
