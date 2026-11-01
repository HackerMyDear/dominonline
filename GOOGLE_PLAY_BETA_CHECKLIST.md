# Google Play — first beta (1.0.0-beta.1)

Status on 2026-11-01. "Claude" = done in code here; "Siz" = needs your account, decision or secret.

| # | Item | Status | Who |
|---|---|---|---|
| 1 | Version `1.0.0-beta.1`, versionCode `StoreVersion=1` | Done (`Config/DefaultGame.ini`, `Config/Android/AndroidEngine.ini`). Raise `StoreVersion` by 1 for every upload. | Claude |
| 2 | Package name `com.poslandika.dominonline` | Done in `AndroidEngine.ini`, `DefaultAccount.ini`, Android manifest (`DominonlineAccount_Android.xml`), account code/tests, tools and local `supabase/config.toml`. **You:** Supabase dashboard → Authentication → URL Configuration → Redirect URLs → add `com.poslandika.dominonline.auth://oauth/callback/**` (keep the old one until no test phone uses the old APK). The old test app `com.YourCompany.Dominonline` on your phone is a different app: uninstall it. | Claude + Siz |
| 3 | AAB | At packaging time: Project Settings → Android → **Generate Bundle (AAB)** = on (`bEnableBundle=True`), Shipping configuration. | Siz (packaging) |
| 4 | Upload key (keystore) | You create it; never commit it or write its password to a file. See "Upload key" below. | Siz |
| 5 | Privacy policy | Draft: `Web/privacy/index.html`. Fill `{{DEVELOPER_NAME}}`, `{{CONTACT_EMAIL}}`, `{{EFFECTIVE_DATE}}`, `{{DELETION_URL}}`, publish, put the URL in Play Console → App content. | Siz |
| 6 | Account deletion | In game: Account → HESABI SİL (Claude). Web page: `Web/account-deletion/index.html` (fill `{{CONTACT_EMAIL}}`). Server: apply `supabase/migrations/20261101180000_self_service_account_deletion.sql`. | Claude + Siz (apply, publish) |
| 7 | Data safety form | Use section 1–2 of the privacy policy: email, name/username, game progress, collected, encrypted in transit, deletable, not shared/sold. | Siz |
| 8 | Content rating, target audience (13+), store listing, screenshots | Play Console forms. | Siz |
| 9 | Closed testing | Personal developer accounts: 12+ testers opted in for 14 days before production. | Siz |
| 10 | Dev QA plugin | `Plugins/DominoDevQA` is `TargetConfigurationAllowList: ["Development"]`, so a **Shipping** build does not contain it. Remove the plugin and its `.uproject` entry before release as its description says, or keep it — Shipping is already clean. | Siz |
| 11 | Coin sales | Not in this beta. When added: Google Play Billing only. | Later |
| 12 | Phone check | HƏLƏ YOXLANMAYIB: sounds, vibration, back key, small HUD text (U4), account deletion end-to-end. | Siz |

## Upload key

Google keeps the real app signing key (Play App Signing). You only sign uploads with your own upload key:

```
keytool -genkeypair -v -keystore dominonline-upload.keystore -alias dominonline-upload -keyalg RSA -keysize 2048 -validity 10000
```

`keytool` comes with the JDK that Android Studio installs. Store the file and password outside the project (password manager + a backup). In UE: Project Settings → Android → Distribution Signing → Key Store / Key Alias, and type the password there, not into a committed ini.

## Publishing the two web pages

Any static host works. With Cloudflare (already used for online play): Cloudflare dashboard → Workers & Pages → Create → Pages → Upload assets → upload the `Web` folder. Pages: `https://<project>.pages.dev/privacy/` and `https://<project>.pages.dev/account-deletion/`.

For "Google ilə daxil ol" on the deletion page, add `https://<project>.pages.dev/account-deletion/` to Supabase → Authentication → URL Configuration → Redirect URLs.
