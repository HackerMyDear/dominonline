// Account deletion flow: signs in (or reuses existing session) and invokes delete_my_account RPC.
(function () {
  const { client, $ } = window.site;
  const say = (text, ok) => {
    $("msg").textContent = text;
    $("msg").className = ok ? "msg ok" : "msg";
  };

  async function show() {
    const { data } = await client.auth.getSession();
    const user = data.session && data.session.user;
    $("signin").hidden = !!user;
    $("confirm").hidden = !user;
    if (user) $("who").textContent = user.email || "qonaq hesabı";
  }

  $("signin-btn").onclick = async () => {
    say("");
    const { error } = await client.auth.signInWithPassword({
      email: $("email").value.trim(),
      password: $("password").value
    });
    $("password").value = "";
    if (error) return say("Daxil olmaq alınmadı. E-poçtu və parolu yoxlayın.");
    show();
  };

  $("google-btn").onclick = () => client.auth.signInWithOAuth({
    provider: "google",
    options: { redirectTo: location.origin + location.pathname }
  });

  $("agree").onchange = e => { $("delete-btn").disabled = !e.target.checked; };
  $("signout-btn").onclick = async () => { await client.auth.signOut(); say(""); show(); };

  $("delete-btn").onclick = async () => {
    $("delete-btn").disabled = true;
    const { data, error } = await client.rpc("delete_my_account", { confirmation: "DELETE_MY_ACCOUNT" });
    if (error) {
      $("delete-btn").disabled = false;
      return say(String(error.message).includes("admin_account")
        ? "Admin hesabı buradan silinmir. Əvvəlcə admin rolunu başqa adminə ötürün."
        : "Hesab silinmədi. Bir az sonra yenidən cəhd edin.");
    }
    await client.auth.signOut({ scope: "local" });
    $("signin").hidden = true;
    $("confirm").hidden = true;
    say(data && data.deleted ? "Hesabınız və şəxsi məlumatlarınız silindi; turnir və matç tarixçəsindəki qeydlər anonimləşdirildi." : "Hesab silindi.", true);
  };

  show();
})();
