// Public landing page for a shared table link (/t/<32 hex>). It never touches the match:
// the id is only echoed into a dominonline:// deep link that the app validates again.
export const androidPackage = "com.poslandika.dominonline";
const storeUrl = `https://play.google.com/store/apps/details?id=${androidPackage}`;

export function tableInviteId(pathname: string): string | null {
  const m = /^\/t\/([0-9a-f]{32})$/.exec(pathname);
  return m ? m[1] : null;
}

export function tableInvitePage(id: string, method: string): Response {
  if (method !== "GET" && method !== "HEAD") return new Response("method_not_allowed", { status: 405 });
  const deepLink = `dominonline://table/${id}`;
  const intentLink = `intent://table/${id}#Intent;scheme=dominonline;package=${androidPackage};` +
    `S.browser_fallback_url=${encodeURIComponent(storeUrl)};end`;
  const html = `<!doctype html>
<html lang="az"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Domino stoluna dəvət</title>
<meta property="og:title" content="Domino stoluna dəvət">
<meta property="og:description" content="Dostun səni Dominonline-da öz stoluna çağırır. Toxun və qoşul!">
<meta property="og:type" content="website">
<meta name="robots" content="noindex">
<style>
:root{color-scheme:dark}
body{margin:0;min-height:100vh;display:flex;align-items:center;justify-content:center;background:#14100c;color:#f4ead8;font:16px/1.5 system-ui,sans-serif;padding:16px;box-sizing:border-box}
main{max-width:420px;width:100%;text-align:center;background:#221a13;border:1px solid #6b5332;border-radius:20px;padding:32px 24px}
h1{font-size:24px;margin:0 0 8px;color:#e6c27a}
p{margin:0 0 24px;color:#cbbba1}
a.btn{display:block;padding:16px;border-radius:14px;background:#d9a943;color:#1d150c;font-weight:700;text-decoration:none;margin-bottom:12px}
a.alt{color:#e6c27a;font-size:14px}
</style></head><body><main>
<h1>Domino stoluna dəvət</h1>
<p>Dostun səni öz stoluna çağırır. Oyunu aç və birbaşa yerinə otur.</p>
<a class="btn" id="open" href="${intentLink}">Oyunu aç</a>
<a class="alt" href="${storeUrl}">Oyun yoxdur? Google Play-dən yüklə</a>
</main><script>
if(/android/i.test(navigator.userAgent))location.href=${JSON.stringify(intentLink)};
else document.getElementById("open").href=${JSON.stringify(deepLink)};
</script></body></html>`;
  return new Response(method === "HEAD" ? null : html, {
    status: 200,
    headers: {
      "content-type": "text/html; charset=utf-8",
      "cache-control": "public, max-age=300",
      "x-content-type-options": "nosniff",
      "referrer-policy": "no-referrer",
      "content-security-policy": "default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; img-src 'none'; base-uri 'none'; form-action 'none'; frame-ancestors 'none'",
    },
  });
}
