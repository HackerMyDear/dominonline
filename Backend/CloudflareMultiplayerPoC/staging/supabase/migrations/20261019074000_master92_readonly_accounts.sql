-- STAGING ONLY: hlqwjmijgnodkrzsabpm. Apply through the pinned staging runner.
-- No production link, Auth credentials, admin roles or reward writers are used.
begin;
set local lock_timeout = '5s';
set local statement_timeout = '30s';

do $gate$
begin
 if (select count(*) from auth.users where id in (
  'be3052e4-d8a6-4eaa-a7b0-af1db5a5e6c3', '2308e948-989f-4ff3-b23e-ddec67334fdb',
  '1c640cfc-da3e-40dc-825b-196dddb51056', '338026bb-c9a2-499b-bc06-31bf3a6adf5d'
 ) and role='authenticated' and aud='authenticated' and not is_anonymous) <> 4 then
  raise exception 'The four verified staging Auth users are required';
 end if;
 if to_regclass('public.profiles') is not null
    or to_regprocedure('public.get_my_role()') is not null
    or to_regprocedure('public.get_my_progression()') is not null
    or exists(select 1 from pg_catalog.pg_namespace where nspname='dominonline_staging_meta') then
  raise exception 'Existing account contracts require review; refusing to overwrite';
 end if;
end;
$gate$;

create schema dominonline_staging_meta authorization postgres;
revoke all on schema dominonline_staging_meta from public, anon, authenticated, service_role;
create table dominonline_staging_meta.migrations (
 version text primary key,
 project_ref text not null check(project_ref='hlqwjmijgnodkrzsabpm'),
 applied_at timestamptz not null default now()
);
revoke all on dominonline_staging_meta.migrations from public, anon, authenticated, service_role;

create table public.profiles (
 id uuid primary key references auth.users(id) on delete cascade,
 username text not null unique check(username collate "C" ~ '^[A-Za-z0-9_]{3,20}$'),
 display_name text not null check(char_length(display_name) between 1 and 64),
 level integer not null default 1 check(level=1),
 xp bigint not null default 0 check(xp=0),
 coins bigint not null default 0 check(coins=0),
 created_at timestamptz not null default now(),
 updated_at timestamptz not null default now()
);
alter table public.profiles enable row level security;
alter table public.profiles force row level security;
revoke all on public.profiles from public, anon, authenticated, service_role;
grant select on public.profiles to authenticated;
create policy staging_profiles_read_own on public.profiles for select to authenticated
 using ((select auth.uid())=id);

-- Initialize only the four newly verified staging identities, with zero economy.
-- There is no UPDATE, ON CONFLICT, signup hook or production balance copy.
insert into public.profiles(id,username,display_name) values
 ('be3052e4-d8a6-4eaa-a7b0-af1db5a5e6c3','stage_p1','Staging Player 1'),
 ('2308e948-989f-4ff3-b23e-ddec67334fdb','stage_p2','Staging Player 2'),
 ('1c640cfc-da3e-40dc-825b-196dddb51056','stage_p3','Staging Player 3'),
 ('338026bb-c9a2-499b-bc06-31bf3a6adf5d','stage_p4','Staging Player 4');

create function public.get_my_role() returns text
language plpgsql stable security invoker set search_path='' as $role$
begin
 if auth.uid() is null or not exists(select 1 from public.profiles p where p.id=auth.uid()) then
  raise exception using errcode='42501',message='Staging profile required';
 end if;
 return 'player';
end;
$role$;
revoke all on function public.get_my_role() from public, anon, authenticated, service_role;
grant execute on function public.get_my_role() to authenticated;

create function public.get_my_progression()
returns table(level integer,total_xp bigint,level_start_xp bigint,next_level integer,next_level_xp bigint)
language plpgsql stable security invoker set search_path='' as $progression$
begin
 if auth.uid() is null then
  raise exception using errcode='42501',message='Authentication required';
 end if;
 return query select p.level,p.xp,0::bigint,2,100::bigint
  from public.profiles p where p.id=auth.uid();
end;
$progression$;
revoke all on function public.get_my_progression() from public, anon, authenticated, service_role;
grant execute on function public.get_my_progression() to authenticated;

comment on table public.profiles is
 'Isolated MASTER 9.2 staging account contract. Own-row reads only; XP/Coin writes and admin/reward integration disabled.';
comment on function public.get_my_role() is
 'Staging-only verified profile role; user metadata never grants admin privileges.';
comment on function public.get_my_progression() is
 'Read-only staging level-one progression; no award path. Economy constraints require explicit future migration review.';
insert into dominonline_staging_meta.migrations(version,project_ref)
 values('20261019074000_master92_readonly_accounts','hlqwjmijgnodkrzsabpm');
notify pgrst, 'reload schema';
commit;
