-- Run once through the authenticated CLI/SQL Editor AFTER the account exists.
-- Operational email lookup only; authorization thereafter is UUID + backend row.
-- Does not create an Auth user, password, profile, or alter metadata.
begin;
do $$
declare account_id uuid; matches bigint;
begin
    select count(*),min(id::text)::uuid into matches,account_id from auth.users
        where lower(email)='poslandika@gmail.com';
    if matches <> 1 then raise exception 'Create/sign in to the intended Auth account first; expected exactly one matching UUID'; end if;
    if not exists(select 1 from public.profiles where id=account_id) then
        raise exception 'Account profile missing; repair the profile through a reviewed backend step first';
    end if;
    insert into public.user_roles(user_id,role) values(account_id,'admin')
        on conflict(user_id) do update set role=excluded.role;
end $$;
select r.role, count(*) as assigned_accounts from public.user_roles r
    join auth.users u on u.id=r.user_id where lower(u.email)='poslandika@gmail.com' group by r.role;
commit;
