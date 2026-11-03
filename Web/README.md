# Dominonline sayt

Statik sayt, build addımı yoxdur. Hesab sistemi oyunla eynidir (Supabase), ona görə saytda yaradılan hesabla oyuna da daxil olmaq olur.

| Səhifə | Yol |
|---|---|
| Ana səhifə (3D scroll, domino zənciri) | `/` |
| Giriş / qeydiyyat / Google | `/login/` |
| Parol yeniləmə | `/reset-password/` |
| Profil (səviyyə, XP, coin, ad dəyişmə) | `/profile/` |
| Reytinq (top 50) | `/leaderboard/` |
| Xəbərlər (admin paneldən, `news.json` ehtiyat) | `/news/` |
| Sual-cavab və "Bizə yaz" forması | `/faq/` |
| Admin panel (yalnız `admin` rolu) | `/admin/` |
| Qaydalar, Məxfilik, Hesabı sil | `/terms/`, `/privacy/`, `/account-deletion/` |

## 1. Linkləri doldur

`assets/config.js`: `telegramUrl`, `telegramChatUrl`, `contactEmail` və s. Boş qalan linklər saytda gizlənir.
`privacy/` və `terms/` səhifələrindəki `{{CONTACT_EMAIL}}`, `{{DEVELOPER_NAME}}`, `{{EFFECTIVE_DATE}}`, `{{DELETION_URL}}` yerlərini əl ilə doldur.

## 2. Firebase Hosting (pulsuz Spark planı)

```
npm install -g firebase-tools
firebase login
cd Web
firebase use --add        # Firebase Console-da yaratdığın layihəni seç
firebase deploy --only hosting
```

Sayt `https://<layihə>.web.app` ünvanında açılacaq.

## 3. Supabase ayarları (bir dəfə)

Supabase Dashboard → Authentication → URL Configuration:
- **Site URL**: `https://<layihə>.web.app`
- **Redirect URLs**-a əlavə et:
  - `https://<layihə>.web.app/**` (sayt)
  - `com.poslandika.dominonline.auth://oauth/callback/**` (oyun, Android)

Bunsuz e-poçt təsdiqi, parol yeniləmə və Google girişi saytın və ya oyunun özünə qayıtmır,
Supabase istifadəçini Site URL-ə göndərir. Siyahıda olmayan ünvanlar üçün joker (`*.trycloudflare.com` kimi)
əlavə etmə: istənilən kəs belə domen açıb giriş kodlarını ələ keçirə bilər.

Reytinq üçün `supabase/migrations/20261102120000_public_leaderboard.sql` miqrasiyası tətbiq olunmalıdır (`supabase db push`). Tətbiq olunana qədər reytinq səhifəsi "hələ aktiv deyil" yazır.

## Admin panel

`/admin/` (profildə "Admin panel" düyməsi) yalnız `public.user_roles`-da `admin` rolu olan hesaba açılır:
xəbərlər, sual-cavab, elan zolağı, linklər (Telegram, Instagram, e-poçt...) və oyunçu rəyləri.
Hüquqlar Supabase RLS ilə yoxlanır, səhifəni gizlətmək yalnız görünüşdür.
Lazımi cədvəllər: `supabase/migrations/20261103120000_site_content_admin.sql` (`supabase db push`).
Admin paneldə doldurulan linklər `config.js`-dəkiləri üstələyir.

## Lokal baxış

```
python -m http.server 5174 --directory Web
```
