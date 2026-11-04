// Scroll-driven 3D scene for the home page: a winding chain of dominoes on a café table
// topples as the page scrolls, the camera rides along the falling front, and the last
// section pulls up to an overhead view of the whole chain.
(function () {
  const root = document.documentElement;
  const canvas = document.getElementById("scene");
  const reduced = window.matchMedia("(prefers-reduced-motion: reduce)").matches;
  if (!window.THREE || reduced || !canvas) { root.classList.add("no-3d"); return; }

  let renderer;
  try { renderer = new THREE.WebGLRenderer({ canvas, antialias: true }); }
  catch (e) { root.classList.add("no-3d"); return; }

  const mobile = window.innerWidth < 720;
  renderer.setPixelRatio(Math.min(window.devicePixelRatio || 1, mobile ? 1.5 : 2));
  renderer.shadowMap.enabled = !mobile;
  renderer.shadowMap.type = THREE.PCFSoftShadowMap;
  renderer.outputEncoding = THREE.sRGBEncoding;

  const BG = 0x1c110a;
  const scene = new THREE.Scene();
  scene.background = new THREE.Color(BG);
  scene.fog = new THREE.Fog(BG, 14, 42);

  // The room around the table: a low wall and floor-to-ceiling windows looking out on a night
  // city, so the band above the fogged far edge of the table reads as a place, not a black void.
  // It ignores fog (it is painted with its own depth) and its foot is the fog colour, so the
  // table melts into it. three r128 mixes fog in after output encoding, so the fog shows as the
  // raw hex; the texture is marked sRGB so its painted colours come out unchanged and match.
  function cityWall() {
    const W = 4096, H = 640, U = H / 22; // U = pixels per world unit of wall height
    const c = document.createElement("canvas");
    c.width = W; c.height = H;
    const g = c.getContext("2d");
    const hex = "#" + BG.toString(16).padStart(6, "0");
    let seed = 11;
    const rnd = () => ((seed = (seed * 16807) % 2147483647) / 2147483647);
    const y = units => H - units * U; // canvas y of a height above the table
    const sill = 1.4, horizon = 2.6;

    // Night sky with a warm city haze along the horizon.
    const sky = g.createLinearGradient(0, 0, 0, y(sill));
    sky.addColorStop(0, "#03050c");
    sky.addColorStop(0.55, "#0a1222");
    sky.addColorStop(0.82, "#2a1c2c");
    sky.addColorStop(1, "#4a2c1e");
    g.fillStyle = sky;
    g.fillRect(0, 0, W, H);
    for (let i = 0; i < 160; i++) {
      g.fillStyle = `rgba(220,230,255,${0.15 + rnd() * 0.4})`;
      g.fillRect(rnd() * W, rnd() * y(12), 1.5, 1.5);
    }

    // Three skyline layers, smaller and hazier with distance, so the city reads as far away.
    function skyline(base, minH, maxH, body, lit, litChance) {
      let x = 0;
      while (x < W) {
        const w = 16 + rnd() * 60, h = (minH + rnd() * (maxH - minH)) * U, top = y(base) - h;
        g.fillStyle = body;
        g.fillRect(x, top, w, h + 2);
        if (rnd() < 0.12) g.fillRect(x + w / 2 - 1, top - 14, 2, 14); // antenna
        if (rnd() < 0.1) { g.fillStyle = "rgba(255,60,50,.9)"; g.fillRect(x + w / 2 - 1.5, top - 16, 3, 3); }
        for (let wy = top + 4; wy < y(base) - 3; wy += 5)
          for (let wx = x + 3; wx < x + w - 3; wx += 4)
            if (rnd() < litChance) { g.fillStyle = lit[rnd() * lit.length | 0]; g.fillRect(wx, wy, 2, 3); }
        x += w + rnd() * 6;
      }
    }
    skyline(horizon + 0.3, 0.4, 2.2, "#1a1d2e", ["rgba(255,210,140,.3)", "rgba(170,200,255,.25)"], 0.1);
    skyline(horizon, 0.3, 1.5, "#10121d", ["rgba(255,210,140,.5)", "rgba(170,200,255,.4)"], 0.14);
    const haze = g.createLinearGradient(0, y(horizon + 2.5), 0, y(horizon));
    haze.addColorStop(0, "rgba(90,60,70,0)");
    haze.addColorStop(1, "rgba(120,70,40,.35)");
    g.fillStyle = haze;
    g.fillRect(0, y(horizon + 2.5), W, 2.5 * U);
    skyline(horizon - 0.35, 0.2, 1.0, "#07080d", ["rgba(255,205,120,.85)", "rgba(255,240,200,.75)", "rgba(140,210,255,.6)"], 0.22);

    // Window frames: mullions and a transom, dark against the view, with a faint glass sheen.
    g.fillStyle = "#0b0603";
    for (let x = 0; x < W; x += 340) g.fillRect(x, 0, 16, H);
    g.fillRect(0, y(14), W, 12);
    const sheen = g.createLinearGradient(0, 0, W, H);
    sheen.addColorStop(0, "rgba(255,255,255,0)");
    sheen.addColorStop(0.5, "rgba(255,240,220,.04)");
    sheen.addColorStop(1, "rgba(255,255,255,0)");
    g.fillStyle = sheen;
    g.fillRect(0, 0, W, y(sill));

    // Low wall under the windows, fading into the fog colour at the floor.
    const wall = g.createLinearGradient(0, y(sill), 0, H);
    wall.addColorStop(0, "#2a1a0f");
    wall.addColorStop(0.25, "#20140b");
    wall.addColorStop(1, hex);
    g.fillStyle = wall;
    g.fillRect(0, y(sill), W, sill * U);
    g.fillStyle = "rgba(242,202,80,.18)"; // brass rail on the sill
    g.fillRect(0, y(sill) - 3, W, 3);

    const t = new THREE.CanvasTexture(c);
    t.wrapS = THREE.RepeatWrapping;
    t.repeat.x = 2;
    t.encoding = THREE.sRGBEncoding;
    t.anisotropy = renderer.capabilities.getMaxAnisotropy();
    return t;
  }
  const wall = new THREE.Mesh(new THREE.CylinderGeometry(48, 48, 22, 96, 1, true),
    new THREE.MeshBasicMaterial({ map: cityWall(), side: THREE.BackSide, fog: false, transparent: true }));
  wall.position.set(0, 11, 15);
  scene.add(wall);
  const camera = new THREE.PerspectiveCamera(45, 1, 0.1, 120);

  // Warm café light: a soft sky/ground fill and one lamp casting shadows.
  scene.add(new THREE.HemisphereLight(0xffe2b8, 0x20140c, 0.75));
  const lamp = new THREE.DirectionalLight(0xffd59a, 1.0);
  lamp.position.set(6, 14, 4);
  lamp.castShadow = true;
  lamp.shadow.mapSize.set(2048, 2048);
  Object.assign(lamp.shadow.camera, { left: -26, right: 26, top: 26, bottom: -26, near: 1, far: 60 });
  scene.add(lamp, lamp.target);

  // Green felt table with a little noise so it doesn't look like flat plastic.
  function feltTexture() {
    const c = document.createElement("canvas");
    c.width = c.height = 256;
    const g = c.getContext("2d");
    g.fillStyle = "#1f3a2c";
    g.fillRect(0, 0, 256, 256);
    for (let i = 0; i < 9000; i++) {
      const v = Math.random() * 40 | 0;
      g.fillStyle = `rgba(${10 + v},${40 + v},${28 + v},0.35)`;
      g.fillRect(Math.random() * 256, Math.random() * 256, 1, 1);
    }
    const t = new THREE.CanvasTexture(c);
    t.wrapS = t.wrapT = THREE.RepeatWrapping;
    t.repeat.set(24, 24);
    t.encoding = THREE.sRGBEncoding;
    return t;
  }
  const table = new THREE.Mesh(new THREE.PlaneGeometry(140, 140),
    new THREE.MeshStandardMaterial({ map: feltTexture(), roughness: 0.95 }));
  table.rotation.x = -Math.PI / 2;
  table.position.z = 14;
  table.receiveShadow = true;
  scene.add(table);

  // Domino face: ivory, a divider and two halves of pips (0–6).
  const PIPS = {
    0: [], 1: [4], 2: [0, 8], 3: [0, 4, 8], 4: [0, 2, 6, 8], 5: [0, 2, 4, 6, 8], 6: [0, 2, 3, 5, 6, 8]
  };
  const faceCache = {};
  function faceTexture(a, b) {
    const key = a + "-" + b;
    if (faceCache[key]) return faceCache[key];
    const c = document.createElement("canvas");
    c.width = 128; c.height = 256;
    const g = c.getContext("2d");
    g.fillStyle = "#f3e6d3";
    g.fillRect(0, 0, 128, 256);
    g.fillStyle = "#b9a48d";
    g.fillRect(14, 126, 100, 4);
    g.fillStyle = "#c9a95a";
    g.beginPath(); g.arc(64, 128, 6, 0, Math.PI * 2); g.fill();
    g.fillStyle = "#2b1a10";
    [[a, 0], [b, 128]].forEach(([n, y0]) => PIPS[n].forEach(k => {
      const x = 28 + (k % 3) * 36, y = y0 + 28 + (k / 3 | 0) * 36;
      g.beginPath(); g.arc(x, y, 11, 0, Math.PI * 2); g.fill();
    }));
    const t = new THREE.CanvasTexture(c);
    t.encoding = THREE.sRGBEncoding;
    t.anisotropy = renderer.capabilities.getMaxAnisotropy();
    return (faceCache[key] = t);
  }

  const W = 0.5, H = 1.0, D = 0.14, SPACING = 0.62;
  const geo = new THREE.BoxGeometry(W, H, D);
  const ivory = new THREE.MeshStandardMaterial({ color: 0xefe1cc, roughness: 0.35 });

  // An S-shaped path across the table.
  const path = new THREE.CatmullRomCurve3([
    [0, 0], [2.6, 5], [-1.8, 10.5], [2.4, 16], [-0.6, 21.5], [-3.2, 26], [0.5, 30]
  ].map(([x, z]) => new THREE.Vector3(x, 0, z)), false, "catmullrom", 0.5);
  const length = path.getLength();
  const N = Math.floor(length / SPACING);
  const LEAN = Math.asin((SPACING - D) / H);

  const tiles = [];
  for (let i = 0; i < N; i++) {
    const u = (i * SPACING) / length;
    const p = path.getPointAt(u), t = path.getTangentAt(u);
    const face = new THREE.MeshStandardMaterial({ map: faceTexture(Math.random() * 7 | 0, Math.random() * 7 | 0), roughness: 0.35 });
    // Box faces: +x, -x, +y, -y, +z, -z — pips on both broad sides.
    const mesh = new THREE.Mesh(geo, [ivory, ivory, ivory, ivory, face, face]);
    mesh.position.set(0, H / 2, -D / 2); // pivot at the front bottom edge
    mesh.castShadow = mesh.receiveShadow = true;
    const pivot = new THREE.Group();
    pivot.rotation.order = "YXZ";
    pivot.rotation.y = Math.atan2(t.x, t.z);
    pivot.position.copy(p);
    pivot.add(mesh);
    scene.add(pivot);
    tiles.push({ pivot, lean: i === N - 1 ? Math.PI / 2 : LEAN });
  }

  // Past the end of the chain the name is spelled in dominoes laid flat. The text is rendered
  // to a small canvas and each filled cell becomes one tile, so it reads from the overhead shot.
  const WORD = "Dominonline", COLS = 80, CELL_X = 0.5, CELL_Z = 0.26, GAP = 14;
  function wordCells() {
    const g = document.createElement("canvas").getContext("2d");
    const font = "bold 100px Arial, 'Segoe UI', sans-serif";
    g.font = font;
    const widths = [...WORD].map(ch => g.measureText(ch).width);
    const w = Math.ceil(widths.reduce((a, b) => a + b + GAP, 0)) + 8, h = 130;
    g.canvas.width = w; g.canvas.height = h;
    g.font = font; g.textBaseline = "middle"; g.fillStyle = "#fff";
    // Letters drawn one by one with extra spacing so they don't merge at tile resolution.
    let x = 4;
    [...WORD].forEach((ch, i) => { g.fillText(ch, x, h / 2); x += widths[i] + GAP; });
    const px = g.getImageData(0, 0, w, h).data;
    const sx = w / COLS, sz = sx * CELL_Z / CELL_X, cells = [];
    for (let r = 0; r < Math.floor(h / sz); r++) for (let c = 0; c < COLS; c++) {
      const x = Math.floor((c + 0.5) * sx), y = Math.floor((r + 0.5) * sz);
      if (px[(y * w + x) * 4 + 3] > 110) cells.push([c, r]);
    }
    return cells;
  }
  const cells = wordCells();
  const minR = Math.min(...cells.map(c => c[1])), maxR = Math.max(...cells.map(c => c[1]));
  const wordW = COLS * CELL_X, wordD = (maxR - minR + 1) * CELL_Z;
  const wordZ0 = path.getPointAt(1).z + 2.5;
  const wordCenter = new THREE.Vector3(0, 0, wordZ0 + wordD / 2);

  // Four pip variants, each one InstancedMesh, so ~250 tiles stay a handful of draw calls.
  const flatGeo = new THREE.BoxGeometry(CELL_X * 0.94, 0.07, CELL_Z * 0.92);
  const VARIANTS = 4;
  const groups = Array.from({ length: VARIANTS }, () => []);
  const word = cells.map(([c, r]) => {
    const t = {
      x: (c - (COLS - 1) / 2) * CELL_X, z: wordZ0 + (r - minR + 0.5) * CELL_Z,
      d: c / (COLS - 1) + Math.random() * 0.12,
      rx: (Math.random() - 0.5) * 6, ry: (Math.random() - 0.5) * 6, rz: (Math.random() - 0.5) * 6
    };
    const g = groups[Math.random() * VARIANTS | 0];
    t.slot = g.length;
    g.push(t);
    return t;
  });
  const wordMeshes = groups.map(list => {
    const tex = faceTexture(Math.random() * 7 | 0, Math.random() * 7 | 0).clone();
    tex.center.set(0.5, 0.5);
    tex.rotation = Math.PI / 2; // portrait face texture onto a tile lying along x
    tex.needsUpdate = true;
    const face = new THREE.MeshStandardMaterial({ map: tex, roughness: 0.35 });
    const m = new THREE.InstancedMesh(flatGeo, [ivory, ivory, face, ivory, ivory, ivory], Math.max(1, list.length));
    m.count = list.length;
    m.castShadow = m.receiveShadow = true;
    m.instanceMatrix.setUsage(THREE.DynamicDrawUsage);
    list.forEach(t => { t.mesh = m; });
    scene.add(m);
    return m;
  });
  const dummy = new THREE.Object3D();

  const clamp01 = x => Math.max(0, Math.min(1, x));
  const smooth = (a, b, x) => { const t = clamp01((x - a) / (b - a)); return t * t * (3 - 2 * t); };

  // Scroll progress: 0 at the top, 1 at the bottom of the story.
  const story = document.querySelector(".story");
  function scrollProgress() {
    const max = story.offsetHeight - window.innerHeight;
    return max > 0 ? clamp01(window.scrollY / max) : 0;
  }

  const sections = Array.from(story.querySelectorAll("section"));
  const dots = document.getElementById("progress");
  dots.innerHTML = sections.map(() => "<span></span>").join("");
  function updateDots() {
    const mid = window.scrollY + window.innerHeight / 2;
    sections.forEach((s, i) => dots.children[i].classList.toggle("on", mid >= s.offsetTop && mid < s.offsetTop + s.offsetHeight));
  }

  let shown = 0; // eased progress actually rendered
  const camPos = new THREE.Vector3(), look = new THREE.Vector3();
  const up = new THREE.Vector3(0, 1, 0), side = new THREE.Vector3();
  const chasePos = new THREE.Vector3(), chaseLook = new THREE.Vector3();
  const topPos = new THREE.Vector3(), topLook = new THREE.Vector3();
  let topHeight = 24;

  // Final shot: high enough that the whole word fits the screen width (and depth),
  // tilted a little for depth and aimed so the word sits above the bottom panel.
  function fitWord() {
    const vf = camera.fov * Math.PI / 180;
    const hf = 2 * Math.atan(Math.tan(vf / 2) * camera.aspect);
    topHeight = Math.max(12, (wordW * 0.56) / Math.tan(hf / 2), (wordD * 1.4) / Math.tan(vf / 2));
    const shift = topHeight * Math.tan(vf / 2) * 0.28;
    topLook.copy(wordCenter).setZ(wordCenter.z + shift);
    topPos.set(wordCenter.x, topHeight, topLook.z + topHeight * 0.32);
    camera.far = topHeight * 2 + 60;
  }

  function placeWord(p) {
    // Tiles rain down left to right once the chain has finished falling.
    const drop = smooth(0.82, 0.97, p);
    word.forEach(t => {
      const k = clamp01((drop * 1.75 - t.d) / 0.6);
      if (k <= 0) dummy.scale.setScalar(0);
      else {
        const e = 1 - k;
        dummy.scale.setScalar(1);
        dummy.position.set(t.x, 0.036 + e * e * 7, t.z);
        dummy.rotation.set(e * t.rx, e * t.ry, e * t.rz);
      }
      dummy.updateMatrix();
      t.mesh.setMatrixAt(t.slot, dummy.matrix);
    });
    wordMeshes.forEach(m => { m.instanceMatrix.needsUpdate = true; });
  }

  function place(p) {
    // Toppling runs from 4% to 84% of the scroll; the rest is the overhead reveal.
    const fall = smooth(0.04, 0.84, p);
    const front = fall * (N + 1.5);
    tiles.forEach((t, i) => {
      const k = clamp01((front - i) / 1.6);
      t.pivot.rotation.x = k * k * t.lean;
    });

    const fi = Math.min(N - 1, Math.max(0, front - 1));
    const u = (fi * SPACING) / length;
    const target = path.getPointAt(u), tan = path.getTangentAt(u);
    side.crossVectors(up, tan).normalize();
    const sway = Math.sin(p * Math.PI * 3) * 1.2;
    // Side-on and slightly behind, so the falling front and the tiles about to fall are both in frame.
    // Low enough that the windows and the city show across the top of the frame.
    chasePos.copy(target).addScaledVector(tan, -1.6).addScaledVector(side, 3.0 + sway).setY(1.7 + p * 0.8);
    chaseLook.copy(target).addScaledVector(tan, 1.2).setY(0.75);

    placeWord(p);
    const reveal = smooth(0.8, 0.97, p);
    scene.fog.near = 14 + reveal * topHeight * 0.8;
    scene.fog.far = 42 + reveal * topHeight * 1.6;
    // The overhead shot would see the wall as a ring around the table, so it fades out.
    wall.material.opacity = 1 - reveal;
    wall.visible = reveal < 0.999;
    camPos.lerpVectors(chasePos, topPos, reveal);
    look.lerpVectors(chaseLook, topLook, reveal);
    camera.position.copy(camPos);
    camera.lookAt(look);
    lamp.position.set(camPos.x + 6, 14, camPos.z + 4);
    lamp.target.position.copy(look);
  }

  function resize() {
    const w = window.innerWidth, h = window.innerHeight;
    renderer.setSize(w, h, false);
    camera.aspect = w / h;
    camera.fov = w < h ? 60 : 45;
    fitWord();
    camera.updateProjectionMatrix();
  }
  window.addEventListener("resize", resize);
  window.addEventListener("scroll", updateDots, { passive: true });
  resize();
  updateDots();

  shown = scrollProgress();
  (function frame() {
    const target = scrollProgress();
    shown += (target - shown) * 0.08;
    if (Math.abs(target - shown) < 1e-4) shown = target;
    place(shown);
    renderer.render(scene, camera);
    requestAnimationFrame(frame);
  })();
})();
