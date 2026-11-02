-- Public leaderboard for the website. Exposes only username, display name, level and XP of the
-- top players; email, coins and ids stay private. Admin/operator accounts are not ranked.
begin;

create or replace function public.get_leaderboard(max_rows integer default 50)
returns table(rank bigint, username text, display_name text, level integer, xp bigint)
language sql
stable
security definer
set search_path = ''
as $$
    select pg_catalog.row_number() over (order by p.xp desc, p.created_at),
           p.username, p.display_name, p.level, p.xp
    from public.profiles p
    where not exists (select 1 from public.user_roles r where r.user_id = p.id and r.role = 'admin')
    order by p.xp desc, p.created_at
    limit least(greatest(coalesce(max_rows, 50), 1), 100);
$$;

revoke all on function public.get_leaderboard(integer) from public;
grant execute on function public.get_leaderboard(integer) to anon, authenticated;

comment on function public.get_leaderboard(integer) is 'Public top players by XP for the website; capped at 100 rows, no private columns.';

commit;
