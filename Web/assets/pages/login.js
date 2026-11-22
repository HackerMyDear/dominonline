// Login, registration, email OTP confirmation, password reset link, and Google Sign-In.
(function () {
  const { client, $, say } = window.site;
  const msg = $("msg");

  function tab(register) {
    $("tab-login").setAttribute("aria-selected", String(!register));
    $("tab-register").setAttribute("aria-selected", String(register));
    $("login-form").hidden = register;
    $("register-form").hidden = !register;
    $("code-form").hidden = true;
    say(msg, "");
  }

  // Signup e-mails carry a code (the game enters it too), so the site asks for the same code.
  let codeEmail = "";
  function askCode(email, text) {
    codeEmail = email;
    $("login-form").hidden = $("register-form").hidden = true;
    $("code-form").hidden = false;
    $("code-email").textContent = email + " ünvanına göndərilən kodu yaz. Spam qovluğuna da bax.";
    $("c-code").value = "";
    $("c-code").focus();
    say(msg, text, true);
  }

  $("code-form").onsubmit = async e => {
    e.preventDefault();
    say(msg, "Yoxlanılır…", true);
    const { error } = await client.auth.verifyOtp({ email: codeEmail, token: $("c-code").value.trim(), type: "signup" });
    if (!error) return location.replace("/profile/");
    say(msg, "Kod səhvdir və ya vaxtı bitib. Yoxla və ya yeni kod istə.");
  };

  $("resend").onclick = async e => {
    e.preventDefault();
    say(msg, "Göndərilir…", true);
    const { error } = await client.auth.resend({ type: "signup", email: codeEmail });
    if (error) return say(msg, /rate|limit|seconds/i.test(String(error.message))
      ? "Çox cəhd oldu. Bir neçə dəqiqə sonra yenidən yoxla."
      : "Kod göndərilmədi. Bir az sonra yenidən yoxla.");
    say(msg, "Yeni kod göndərildi.", true);
  };

  $("tab-login").onclick = () => tab(false);
  $("tab-register").onclick = () => tab(true);
  if (location.hash === "#register") tab(true);

  // Supabase returns OAuth / email-link failures as ?error=…&error_description=… (or in the hash).
  const back = new URLSearchParams(location.search + "&" + location.hash.slice(1));
  if (back.get("error")) {
    say(msg, back.get("error") === "access_denied"
      ? "Google girişi ləğv olundu və ya icazə verilmədi."
      : "Giriş alınmadı: " + (back.get("error_description") || back.get("error")));
    history.replaceState(null, "", location.pathname);
  }

  // Already signed in (or just returned from Google / an email link) -> profile.
  window.site.session().then(s => { if (s) location.replace("/profile/"); });
  client.auth.onAuthStateChange((event, s) => { if (s && event === "SIGNED_IN") location.replace("/profile/"); });

  $("login-form").onsubmit = async e => {
    e.preventDefault();
    say(msg, "Yoxlanılır…", true);
    const loginEmail = $("l-email").value.trim();
    const { error } = await client.auth.signInWithPassword({ email: loginEmail, password: $("l-pass").value });
    $("l-pass").value = "";
    if (!error) return location.replace("/profile/");
    if (/confirm/i.test(error.message)) return askCode(loginEmail, "E-poçtun hələ təsdiqlənməyib.");
    say(msg, "Daxil olmaq alınmadı. E-poçtu və parolu yoxla.");
  };

  $("register-form").onsubmit = async e => {
    e.preventDefault();
    const username = $("r-username").value.trim(), display = $("r-display").value.trim();
    const email = $("r-email").value.trim(), pass = $("r-pass").value;
    if (!/^[A-Za-z0-9_]{3,20}$/.test(username)) return say(msg, "İstifadəçi adı 3–20 simvol olmalıdır: latın hərfləri, rəqəm və _.");
    if (!display) return say(msg, "Görünən adı yaz.");
    if (pass.length < 8) return say(msg, "Parol ən azı 8 simvol olmalıdır.");
    if (pass !== $("r-pass2").value) return say(msg, "Parollar eyni deyil.");
    say(msg, "Hesab yaradılır…", true);
    const { data, error } = await client.auth.signUp({
      email, password: pass,
      options: { data: { username, display_name: display }, emailRedirectTo: location.origin + "/login/" }
    });
    $("r-pass").value = $("r-pass2").value = "";
    if (error) {
      const m = String(error.message);
      return say(msg, /rate|limit/i.test(m) ? "Çox cəhd oldu. Bir neçə dəqiqə sonra yenidən yoxla."
        : /username|database|unique|duplicate/i.test(m) ? "Bu istifadəçi adı artıq tutulub. Başqasını seç."
        : /password/i.test(m) ? "Parol çox zəifdir. Daha uzun və fərqli parol seç."
        : "Qeydiyyat alınmadı. Məlumatları yoxla və yenidən cəhd et.");
    }
    if (data.session) return location.replace("/profile/");
    askCode(email, "Az qaldı! Təsdiq kodunu göndərdik.");
  };

  // Google Sign-In via ID token with SHA-256 nonce bound to this page load.
  const rawNonce = Array.from(crypto.getRandomValues(new Uint8Array(32)), b => b.toString(16).padStart(2, "0")).join("");
  async function initGoogle() {
    const digest = await crypto.subtle.digest("SHA-256", new TextEncoder().encode(rawNonce));
    const hashed = Array.from(new Uint8Array(digest), b => b.toString(16).padStart(2, "0")).join("");
    google.accounts.id.initialize({
      client_id: window.site.cfg.googleClientId,
      nonce: hashed,
      use_fedcm_for_prompt: true,
      callback: async ({ credential }) => {
        say(msg, "Yoxlanılır…", true);
        const { error } = await client.auth.signInWithIdToken({ provider: "google", token: credential, nonce: rawNonce });
        if (!error) return location.replace("/profile/");
        say(msg, "Google girişi alınmadı. Səhifəni yenilə və yenidən cəhd et.");
      }
    });
    google.accounts.id.renderButton($("google-btn"), {
      theme: "filled_black", size: "large", shape: "pill", text: "continue_with", locale: "az",
      width: Math.min(400, $("google-btn").clientWidth || 320)
    });
  }

  function googleFallback() {
    $("google-btn").hidden = true;
    $("google").hidden = false;
  }
  $("google").onclick = () => client.auth.signInWithOAuth({ provider: "google", options: { redirectTo: location.origin + "/login/" } });
  const gsi = document.createElement("script");
  gsi.src = "https://accounts.google.com/gsi/client";
  gsi.async = true;
  gsi.onload = () => initGoogle().catch(googleFallback);
  gsi.onerror = googleFallback;
  document.head.append(gsi);

  $("forgot").onclick = async e => {
    e.preventDefault();
    const email = $("l-email").value.trim();
    if (!email) return say(msg, "Əvvəlcə e-poçt ünvanını yaz.");
    const { error } = await client.auth.resetPasswordForEmail(email, { redirectTo: location.origin + "/reset-password/" });
    say(msg, error ? "Göndərmək alınmadı. Bir az sonra yenidən cəhd et." : "Parolu yeniləmək üçün link e-poçtuna göndərildi.", !error);
  };
})();
