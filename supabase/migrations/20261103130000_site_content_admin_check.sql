-- Fix for 20261103120000: the read policies checked public.user_roles inline, which anon has no
-- SELECT grant on, so every anonymous read of site_news/site_faq failed with 42501. The admin
-- check now goes through one SECURITY DEFINER helper that only answers for the caller's own uid.
begin;

create function public.is_site_admin() returns boolean
language sql stable security definer set search_path = '' as $$
    select exists (select 1 from public.user_roles r
                   where r.user_id = (select auth.uid()) and r.role = 'admin');
$$;
revoke all on function public.is_site_admin() from public, anon, authenticated, service_role;
grant execute on function public.is_site_admin() to anon, authenticated;
comment on function public.is_site_admin() is 'True when the caller has the backend admin role; used by website content policies.';

drop policy site_news_read on public.site_news;
drop policy site_news_admin_write on public.site_news;
drop policy site_faq_read on public.site_faq;
drop policy site_faq_admin_write on public.site_faq;
drop policy site_settings_admin_write on public.site_settings;
drop policy site_feedback_admin_read on public.site_feedback;
drop policy site_feedback_admin_update on public.site_feedback;
drop policy site_feedback_admin_delete on public.site_feedback;

create policy site_news_read on public.site_news for select to anon, authenticated
    using (published or (select public.is_site_admin()));
create policy site_news_admin_write on public.site_news for all to authenticated
    using ((select public.is_site_admin())) with check ((select public.is_site_admin()));

create policy site_faq_read on public.site_faq for select to anon, authenticated
    using (published or (select public.is_site_admin()));
create policy site_faq_admin_write on public.site_faq for all to authenticated
    using ((select public.is_site_admin())) with check ((select public.is_site_admin()));

create policy site_settings_admin_write on public.site_settings for all to authenticated
    using ((select public.is_site_admin())) with check ((select public.is_site_admin()));

create policy site_feedback_admin_read on public.site_feedback for select to authenticated
    using ((select public.is_site_admin()));
create policy site_feedback_admin_update on public.site_feedback for update to authenticated
    using ((select public.is_site_admin())) with check ((select public.is_site_admin()));
create policy site_feedback_admin_delete on public.site_feedback for delete to authenticated
    using ((select public.is_site_admin()));

commit;
