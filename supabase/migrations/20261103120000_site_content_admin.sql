-- Website content managed from the site's /admin/ page: news, FAQ, links/announcement settings
-- and a feedback inbox. Everyone reads published content; only accounts with the backend
-- 'admin' role (public.user_roles, never metadata or email) can write. Admin rights are checked
-- inside each policy through the caller's own user_roles row, so a revoked admin loses access
-- immediately.
begin;

-- News -------------------------------------------------------------------------------------------
create table public.site_news (
    id uuid primary key default gen_random_uuid(),
    slug text not null unique check (slug ~ '^[a-z0-9][a-z0-9-]{0,63}$'),
    published_on date not null default current_date,
    tag text not null default '' check (char_length(tag) <= 24),
    title text not null check (char_length(title) between 1 and 160),
    body text not null check (char_length(body) between 1 and 8000),
    published boolean not null default true,
    created_at timestamptz not null default now(),
    updated_at timestamptz not null default now()
);
create index site_news_published_on_idx on public.site_news (published_on desc, created_at desc);

-- FAQ --------------------------------------------------------------------------------------------
create table public.site_faq (
    id uuid primary key default gen_random_uuid(),
    question text not null check (char_length(question) between 1 and 300),
    answer text not null check (char_length(answer) between 1 and 4000),
    sort_order integer not null default 100,
    published boolean not null default true,
    created_at timestamptz not null default now(),
    updated_at timestamptz not null default now()
);

-- Settings: links shown on the site and the announcement banner --------------------------------
create table public.site_settings (
    key text primary key check (key in (
        'telegramUrl', 'telegramChatUrl', 'playStoreUrl', 'instagramUrl', 'tiktokUrl', 'youtubeUrl',
        'contactEmail', 'bannerText', 'bannerUrl')),
    value text not null default '' check (char_length(value) <= 500),
    updated_at timestamptz not null default now(),
    -- Links must be https so a stolen admin session cannot plant javascript: URLs.
    constraint site_settings_url_https check (
        key not like '%Url' or value = '' or value ~ '^https://[^\s<>"]+$'),
    constraint site_settings_email check (
        key <> 'contactEmail' or value = '' or value ~ '^[^\s@<>"]+@[^\s@<>"]+\.[^\s@<>"]+$')
);

-- Feedback inbox: signed-in players write, admins read -----------------------------------------
create table public.site_feedback (
    id uuid primary key default gen_random_uuid(),
    user_id uuid not null default auth.uid() references auth.users(id) on delete cascade,
    kind text not null check (kind in ('bug', 'idea', 'other')),
    message text not null check (char_length(message) between 5 and 2000),
    contact text not null default '' check (char_length(contact) <= 120),
    resolved boolean not null default false,
    created_at timestamptz not null default now()
);
create index site_feedback_created_idx on public.site_feedback (created_at desc);

create trigger site_news_updated_at before update on public.site_news
    for each row execute function dominonline_private.set_profile_updated_at();
create trigger site_faq_updated_at before update on public.site_faq
    for each row execute function dominonline_private.set_profile_updated_at();
create trigger site_settings_updated_at before update on public.site_settings
    for each row execute function dominonline_private.set_profile_updated_at();

-- Grants and row-level security ------------------------------------------------------------------
alter table public.site_news enable row level security;
alter table public.site_faq enable row level security;
alter table public.site_settings enable row level security;
alter table public.site_feedback enable row level security;

revoke all on public.site_news, public.site_faq, public.site_settings, public.site_feedback
    from public, anon, authenticated;
grant select on public.site_news, public.site_faq, public.site_settings to anon, authenticated;
grant insert, update, delete on public.site_news, public.site_faq, public.site_settings to authenticated;
grant select, delete on public.site_feedback to authenticated;
grant insert (kind, message, contact) on public.site_feedback to authenticated;
grant update (resolved) on public.site_feedback to authenticated;

create policy site_news_read on public.site_news for select to anon, authenticated
    using (published or exists (select 1 from public.user_roles r
                                where r.user_id = (select auth.uid()) and r.role = 'admin'));
create policy site_news_admin_write on public.site_news for all to authenticated
    using (exists (select 1 from public.user_roles r where r.user_id = (select auth.uid()) and r.role = 'admin'))
    with check (exists (select 1 from public.user_roles r where r.user_id = (select auth.uid()) and r.role = 'admin'));

create policy site_faq_read on public.site_faq for select to anon, authenticated
    using (published or exists (select 1 from public.user_roles r
                                where r.user_id = (select auth.uid()) and r.role = 'admin'));
create policy site_faq_admin_write on public.site_faq for all to authenticated
    using (exists (select 1 from public.user_roles r where r.user_id = (select auth.uid()) and r.role = 'admin'))
    with check (exists (select 1 from public.user_roles r where r.user_id = (select auth.uid()) and r.role = 'admin'));

create policy site_settings_read on public.site_settings for select to anon, authenticated using (true);
create policy site_settings_admin_write on public.site_settings for all to authenticated
    using (exists (select 1 from public.user_roles r where r.user_id = (select auth.uid()) and r.role = 'admin'))
    with check (exists (select 1 from public.user_roles r where r.user_id = (select auth.uid()) and r.role = 'admin'));

create policy site_feedback_insert_own on public.site_feedback for insert to authenticated
    with check (user_id = (select auth.uid()));
create policy site_feedback_admin_read on public.site_feedback for select to authenticated
    using (exists (select 1 from public.user_roles r where r.user_id = (select auth.uid()) and r.role = 'admin'));
create policy site_feedback_admin_update on public.site_feedback for update to authenticated
    using (exists (select 1 from public.user_roles r where r.user_id = (select auth.uid()) and r.role = 'admin'))
    with check (exists (select 1 from public.user_roles r where r.user_id = (select auth.uid()) and r.role = 'admin'));
create policy site_feedback_admin_delete on public.site_feedback for delete to authenticated
    using (exists (select 1 from public.user_roles r where r.user_id = (select auth.uid()) and r.role = 'admin'));

-- Light spam guard: at most 5 feedback messages per player per hour.
create function dominonline_private.limit_site_feedback() returns trigger
language plpgsql security definer set search_path = '' as $$
begin
    if (select count(*) from public.site_feedback f
        where f.user_id = new.user_id and f.created_at > now() - interval '1 hour') >= 5 then
        raise exception using errcode = 'P0001', message = 'Feedback rate limit';
    end if;
    return new;
end $$;
revoke all on function dominonline_private.limit_site_feedback() from public, anon, authenticated, service_role;
create trigger site_feedback_rate_limit before insert on public.site_feedback
    for each row execute function dominonline_private.limit_site_feedback();

-- Starting content (moved from Web/news.json) ---------------------------------------------------
insert into public.site_news (slug, published_on, tag, title, body) values
('beta', '2026-11-02', 'Beta', 'Dominonline beta testinə başladı',
 'Android üçün ilk beta versiyası hazırdır. Hesab yarat, dost otağında oyna və tapdığın səhvləri Telegram qrupunda bizə yaz.'),
('sound-and-haptics', '2026-11-01', 'Yenilik', 'Səs, vibrasiya və kafe atmosferi',
 'Növbə siqnalı, geri sayım səsi, vibrasiya və kafe fon səsi əlavə olundu. Səs ayarları bir yerdə birləşdirildi.'),
('computer-levels', '2026-10-30', 'Yenilik', 'Kompüterə qarşı 7 çətinlik səviyyəsi',
 'Yeni başlayanlardan ustalara qədər 7 kompüter rəqibi. Onlayn oyundan əvvəl məşq üçün idealdır.');

insert into public.site_faq (question, answer, sort_order) values
('Oyun pulsuzdur?', 'Bəli. Dominonline pulsuzdur, oynamaq üçün yalnız hesab lazımdır.', 10),
('Saytdakı hesabla oyuna girə bilərəm?', 'Bəli. Sayt və oyun eyni hesab sistemindən istifadə edir: saytda yaratdığın e-poçt/parol və ya Google hesabı ilə oyuna da daxil olursan.', 20),
('Dost otağı necə işləyir?', 'Oyunda "Dost otağı" seç, otaq kodunu dostlarınla paylaş. Onlar kodu daxil edən kimi eyni masaya otururlar.', 30),
('XP və coin necə qazanılır?', 'XP və coin yalnız oyunda qazanılır: onlayn oyunlar, turnirlər və gündəlik mükafatlar. Sayt onları dəyişə bilmir.', 40),
('iPhone versiyası olacaq?', 'Hazırda oyun Android üçün beta mərhələsindədir. iOS versiyası barədə xəbərləri Xəbərlər səhifəsində paylaşacağıq.', 50),
('Hesabımı necə silim?', 'Profil səhifəsində "Hesabı sil" düyməsi ilə və ya /account-deletion/ səhifəsindən. Silinmə geri qaytarılmır.', 60);

insert into public.site_settings (key, value) values
('playStoreUrl', 'https://play.google.com/store/apps/details?id=com.poslandika.dominonline');

comment on table public.site_news is 'Website news, edited from /admin/. Public reads published rows.';
comment on table public.site_faq is 'Website FAQ, edited from /admin/. Public reads published rows.';
comment on table public.site_settings is 'Website links and announcement banner, edited from /admin/.';
comment on table public.site_feedback is 'Player feedback from the website; admins read and resolve.';

commit;
