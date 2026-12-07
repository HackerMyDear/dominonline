// Profile page: player stats, progression bar, display-name update, and admin/logout actions.
(function () {
  const { client, $, say } = window.site;
  const fmt = n => Number(n).toLocaleString("az-AZ");
  const initial = name => (String(name || "D").trim()[0] || "D").toLocaleUpperCase("az-AZ");

  async function load() {
    const s = await window.site.session();
    if (!s) return location.replace("/login/");
    const [{ data: p, error }, { data: prog }] = await Promise.all([
      client.from("profiles").select("username,display_name,level,xp,coins").eq("id", s.user.id).single(),
      client.rpc("get_my_progression")
    ]);
    $("loading").hidden = true;
    if (error || !p) {
      $("loading").hidden = false;
      $("loading").textContent = "Profil yüklənmədi. Səhifəni yenilə.";
      return;
    }
    $("profile").hidden = false;
    $("p-avatar").textContent = initial(p.display_name || p.username);
    $("p-display").textContent = p.display_name;
    $("p-username").textContent = p.username;
    $("p-email").textContent = s.user.email || "";
    $("p-level").textContent = p.level;
    $("p-xp").textContent = fmt(p.xp);
    $("p-coins").textContent = fmt(p.coins);
    $("name").value = p.display_name;
    client.rpc("get_my_role").then(({ data }) => { $("admin-link").hidden = data !== "admin" && data !== "sales";
      if (data === "sales") $("admin-link").textContent = "Qiymətlər paneli"; });

    const g = Array.isArray(prog) ? prog[0] : prog;
    if (g && g.next_level_xp != null) {
      const pct = Math.max(0, Math.min(100, (g.total_xp - g.level_start_xp) / (g.next_level_xp - g.level_start_xp) * 100));
      $("p-bar").style.width = pct + "%";
      if ($("p-pct")) $("p-pct").textContent = Math.round(pct) + "%";
      $("p-next").textContent = `${g.next_level}-ci səviyyəyə ${fmt(g.next_level_xp - g.total_xp)} XP qalıb`;
    } else if (g) {
      $("p-bar").style.width = "100%";
      if ($("p-pct")) $("p-pct").textContent = "100%";
      $("p-next").textContent = "Ən yüksək səviyyədəsən!";
    }
  }

  $("name-form").onsubmit = async e => {
    e.preventDefault();
    const name = $("name").value.trim();
    if (!name) return say($("msg"), "Ad boş ola bilməz.");
    const s = await window.site.session();
    const { error } = await client.from("profiles").update({ display_name: name }).eq("id", s.user.id);
    if (error) return say($("msg"), "Saxlamaq alınmadı.");
    $("p-display").textContent = name;
    $("p-avatar").textContent = initial(name);
    say($("msg"), "Yadda saxlandı.", true);
  };

  $("logout").onclick = async () => { await client.auth.signOut(); location.replace("/"); };
  load();
})();
