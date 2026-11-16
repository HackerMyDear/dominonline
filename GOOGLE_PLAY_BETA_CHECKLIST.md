# Google Play — first beta (1.0.0-beta.1)

Status on 2026-11-07: the Play Console developer account is verified. "Claude" = done in code here; "Siz" = needs your account, decision or secret. Ads: `ADS_PLAN.md`.

| # | Item | Status | Who |
|---|---|---|---|
| 1 | Version `1.0.0-beta.1`, versionCode `StoreVersion=1` | Done (`Config/DefaultGame.ini`, `Config/Android/AndroidEngine.ini`). Raise `StoreVersion` by 1 for every upload. | Claude |
| 2 | Package name `com.poslandika.dominonline` | Done in `AndroidEngine.ini`, `DefaultAccount.ini`, Android manifest (`DominonlineAccount_Android.xml`), account code/tests, tools and local `supabase/config.toml`. **You:** Supabase dashboard → Authentication → URL Configuration → Redirect URLs → add `com.poslandika.dominonline.auth://oauth/callback/**` (keep the old one until no test phone uses the old APK). The old test app `com.YourCompany.Dominonline` on your phone is a different app: uninstall it. | Claude + Siz |
| 3 | AAB | At packaging time: Project Settings → Android → **Generate Bundle (AAB)** = on (`bEnableBundle=True`), Shipping configuration. | Siz (packaging) |
| 4 | Upload key (keystore) | You create it; never commit it or write its password to a file. See "Upload key" below. | Siz |
| 5 | Privacy policy | Live, with the ads section: `https://dominonline-az.web.app/privacy/`. **You:** put the URL in Play Console → App content. | Claude + Siz |
| 6 | Account deletion | In game: Account → HESABI SİL. Web page is live: `https://dominonline-az.web.app/account-deletion/`. Server migration is applied. **You:** put the URL in Play Console → App content → Data deletion. | Claude + Siz |
| 7 | Data safety form | Use section 1–2 of the privacy policy: email, name/username, game progress, collected, encrypted in transit, deletable, not sold. **The game now has AdMob, so data is shared with Google for ads:** add what the Mobile Ads SDK collects, including Device or other IDs (Advertising ID), using Google's list: https://developers.google.com/admob/android/privacy/play-data-disclosure | Siz |
| 8 | Content rating, target audience (13+), store listing, screenshots | Play Console forms. | Siz |
| 8a | Ads declarations | App content → Ads → **Yes, contains ads**. App content → Advertising ID → **Yes**, purpose **Advertising**. The AAB with ads carries the `AD_ID` permission, so Play refuses it without this declaration. | Siz |
| 8b | Website for `app-ads.txt` | Store settings → Contact details → Website = `https://dominonline-az.web.app`. AdMob reads `app-ads.txt` from this domain; the file is already live. | Siz |
| 8c | Which AAB to upload | The AAB in `Binaries/Android` is from 2026-11-03 and has no ads. Wait for the new one after the phone test. Each upload needs a higher `StoreVersion`. | Claude + Siz |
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
