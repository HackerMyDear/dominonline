// Public site configuration. The Supabase URL and publishable key are the same values the game
// ships with (Config/DefaultAccount.ini), so one account works in the game and on the site.
// Empty links are hidden on the page until they are filled in.
window.DOMINO_CONFIG = {
  supabaseUrl: "https://cgrwidizrbruqaturueb.supabase.co",
  publishableKey: "sb_publishable_BohzzBRrBFmqvSYSiVihLQ_yndIxqXK",
  // Google OAuth Web client (the one Supabase's Google provider uses). Public by design; the site
  // signs in with Google's own button so the consent screen shows this site, not supabase.co.
  googleClientId: "758095341381-ekbmipsja0fseuvna3tdpvqfu0cs0l2l.apps.googleusercontent.com",
  telegramUrl: "",      // e.g. "https://t.me/dominonline"
  telegramChatUrl: "",  // optional players' group, e.g. "https://t.me/dominonline_chat"
  playStoreUrl: "https://play.google.com/store/apps/details?id=com.poslandika.dominonline",
  instagramUrl: "",
  tiktokUrl: "",
  youtubeUrl: "",
  contactEmail: "poslandika@gmail.com"      // support address, also used on the privacy and deletion pages
};
