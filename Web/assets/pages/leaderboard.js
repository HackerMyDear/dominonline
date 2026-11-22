// Public leaderboard page: league rating and XP rankings with top-3 podium badges.
(function () {
  const { client, $, esc } = window.site;
  const leagues = { bronze: "Bürünc", silver: "Gümüş", gold: "Qızıl", platinum: "Platin", master: "Usta" };
  const initial = (d, u) => esc((String(d || u || "D").trim()[0] || "D").toLocaleUpperCase("az-AZ"));
  const playerCell = r => `<div class="player-cell">
    <span class="player-mini" aria-hidden="true">${initial(r.display_name, r.username)}</span>
    <span class="player-names"><b>${esc(r.display_name)}</b><small>@${esc(r.username)}</small></span>
  </div>`;
  const leagueBadge = key => leagues[key]
    ? `<span class="league-pill league-${esc(key)}">${leagues[key]}</span>`
    : "";

  const views = {
    rating: {
      rpc: "get_rating_leaderboard",
      hint: "Onlayn matçlarda komanda reytinqi. Hər kəs 1000 xalla başlayır; güclü rəqibə qalib gəlmək daha çox xal verir.",
      head: '<tr><th>#</th><th>Oyunçu</th><th>Liqa</th><th class="num">Reytinq</th><th class="num">Qələbə</th></tr>',
      empty: "Hələ reytinqli matç yoxdur. İlk onlayn qələbə sənin olsun!",
      row: r => `<td><span class="rank-pill">${r.rank}</span></td><td>${playerCell(r)}</td>
        <td>${leagueBadge(r.league)}</td><td class="num">${r.rating}</td><td class="num">${r.wins} / ${r.matches}</td>`,
      cols: 5,
    },
    xp: {
      rpc: "get_leaderboard",
      hint: "Ən çox XP toplayan 50 oyunçu. Cədvəl hər oyundan sonra yenilənir.",
      head: '<tr><th>#</th><th>Oyunçu</th><th class="num">Səviyyə</th><th class="num">XP</th></tr>',
      empty: "Hələ heç kim oynamayıb. İlk sən ol!",
      row: r => `<td><span class="rank-pill">${r.rank}</span></td><td>${playerCell(r)}</td>
        <td class="num">${r.level}</td><td class="num">${Number(r.xp).toLocaleString("az-AZ")}</td>`,
      cols: 4,
    },
  };

  let me = null;
  async function show(name) {
    const view = views[name];
    $("tab-rating").setAttribute("aria-selected", String(name === "rating"));
    $("tab-xp").setAttribute("aria-selected", String(name === "xp"));
    $("hint").textContent = view.hint;
    $("head").innerHTML = view.head;
    $("rows").innerHTML = `<tr><td colspan="${view.cols}" class="muted">Yüklənir…</td></tr>`;
    const { data, error } = await client.rpc(view.rpc, { max_rows: 50 });
    if (error || !data) {
      $("rows").innerHTML = `<tr><td colspan="${view.cols}" class="muted">Reytinq hələ aktiv deyil. Tezliklə!</td></tr>`;
      return;
    }
    if (!data.length) {
      $("rows").innerHTML = `<tr><td colspan="${view.cols}" class="muted">${view.empty}</td></tr>`;
      return;
    }
    $("rows").innerHTML = data.map(r => `<tr class="rank-${r.rank}${r.username === me ? " me" : ""}">${view.row(r)}</tr>`).join("");
  }

  $("tab-rating").onclick = () => show("rating");
  $("tab-xp").onclick = () => show("xp");

  (async () => {
    const s = await window.site.session();
    if (s) {
      const { data: p } = await client.from("profiles").select("username").eq("id", s.user.id).single();
      me = p && p.username;
    }
    show("rating");
  })();
})();
