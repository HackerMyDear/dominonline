// Scroll-driven 3D scene for the home page: beveled ivory dominoes cascade along a
// winding S-curve across an emerald çayxana table overlooking Baku's night skyline, then
// reveal the "Dominonline" word framed inside a gold-embroidered Azerbaijani felt border.
(function () {
  const root = document.documentElement;
  const canvas = document.getElementById("scene");
  const reduced = window.matchMedia("(prefers-reduced-motion: reduce)").matches;
  if (!window.THREE || reduced || !canvas) { root.classList.add("no-3d"); return; }

  let renderer;
  try { renderer = new THREE.WebGLRenderer({ canvas, antialias: true, powerPreference: "high-performance" }); }
  catch (e) { root.classList.add("no-3d"); return; }

  const mobile = window.innerWidth < 768;
  renderer.setPixelRatio(Math.min(window.devicePixelRatio || 1, mobile ? 1.5 : 2));
  renderer.shadowMap.enabled = !mobile;
  renderer.shadowMap.type = THREE.PCFSoftShadowMap;
  renderer.outputEncoding = THREE.sRGBEncoding;
  renderer.toneMapping = THREE.ACESFilmicToneMapping;
  renderer.toneMappingExposure = 1.12;

  const BG = 0x160c06;
  const scene = new THREE.Scene();
  scene.background = new THREE.Color(BG);
  scene.fog = new THREE.Fog(BG, 14, 44);

  // Build a beveled, rounded-corner geometry from an ExtrudeGeometry, separated cleanly
  // into 3 material groups: 0 = front (+Z) face, 1 = back (-Z) face, 2 = smooth bone bevel/rim.
  function createBeveledBox(w, h, d, radius, bevel) {
    const iw = w - bevel * 2, ih = h - bevel * 2, r = Math.max(0.005, radius - bevel);
    const hw = iw / 2, hh = ih / 2;
    const shape = new THREE.Shape();
    shape.moveTo(-hw + r, -hh);
    shape.lineTo(hw - r, -hh);
    shape.quadraticCurveTo(hw, -hh, hw, -hh + r);
    shape.lineTo(hw, hh - r);
    shape.quadraticCurveTo(hw, hh, hw - r, hh);
    shape.lineTo(-hw + r, hh);
    shape.quadraticCurveTo(-hw, hh, -hw, hh - r);
    shape.lineTo(-hw, -hh + r);
    shape.quadraticCurveTo(-hw, -hh, -hw + r, -hh);

    const raw = new THREE.ExtrudeGeometry(shape, {
      depth: Math.max(0.01, d - bevel * 2),
      bevelEnabled: true,
      bevelThickness: bevel,
      bevelSize: bevel,
      bevelSegments: 2,
      curveSegments: 4
    });
    raw.center();
    const g = raw.index ? raw.toNonIndexed() : raw;
    g.computeVertexNormals();

    const pos = g.attributes.position;
    const norm = g.attributes.normal;
    const count = pos.count;

    const frontPos = [], frontNorm = [], frontUv = [];
    const backPos = [], backNorm = [], backUv = [];
    const rimPos = [], rimNorm = [], rimUv = [];

    for (let i = 0; i < count; i += 3) {
      const nz0 = norm.getZ(i), nz1 = norm.getZ(i + 1), nz2 = norm.getZ(i + 2);
      let bucketPos, bucketNorm, bucketUv, mode;
      if (nz0 > 0.985 && nz1 > 0.985 && nz2 > 0.985) {
        bucketPos = frontPos; bucketNorm = frontNorm; bucketUv = frontUv; mode = 1;
      } else if (nz0 < -0.985 && nz1 < -0.985 && nz2 < -0.985) {
        bucketPos = backPos; bucketNorm = backNorm; bucketUv = backUv; mode = -1;
      } else {
        bucketPos = rimPos; bucketNorm = rimNorm; bucketUv = rimUv; mode = 0;
      }
      for (let k = 0; k < 3; k++) {
        const idx = i + k;
        const x = pos.getX(idx), y = pos.getY(idx), z = pos.getZ(idx);
        bucketPos.push(x, y, z);
        bucketNorm.push(norm.getX(idx), norm.getY(idx), norm.getZ(idx));
        const uRaw = (x + hw) / iw;
        const vRaw = (y + hh) / ih;
        bucketUv.push(mode === -1 ? 1 - uRaw : uRaw, vRaw);
      }
    }

    const out = new THREE.BufferGeometry();
    out.setAttribute("position", new THREE.Float32BufferAttribute(frontPos.concat(backPos, rimPos), 3));
    out.setAttribute("normal", new THREE.Float32BufferAttribute(frontNorm.concat(backNorm, rimNorm), 3));
    out.setAttribute("uv", new THREE.Float32BufferAttribute(frontUv.concat(backUv, rimUv), 2));
    const nF = frontPos.length / 3, nB = backPos.length / 3, nR = rimPos.length / 3;
    out.clearGroups();
    if (nF) out.addGroup(0, nF, 0);
    if (nB) out.addGroup(nF, nB, 1);
    if (nR) out.addGroup(nF + nB, nR, 2);
    return out;
  }

  // Panoramic Baku night skyline + warm tea-house window mullions & wainscoting.
  // Material uses toneMapped:false so #160c06 at its base melts seamlessly into scene.fog.
  function cityWall() {
    const W = 4096, H = 680, U = H / 22;
    const c = document.createElement("canvas");
    c.width = W; c.height = H;
    const g = c.getContext("2d");
    const hex = "#" + BG.toString(16).padStart(6, "0");
    let seed = 17;
    const rnd = () => ((seed = (seed * 16807) % 2147483647) / 2147483647);
    const y = units => H - units * U;
    const sill = 1.45, horizon = 2.65;

    // Night sky with warm Caspian twilight haze
    const sky = g.createLinearGradient(0, 0, 0, y(sill));
    sky.addColorStop(0, "#040712");
    sky.addColorStop(0.5, "#0b1428");
    sky.addColorStop(0.8, "#291a26");
    sky.addColorStop(1, "#4e2d1b");
    g.fillStyle = sky;
    g.fillRect(0, 0, W, H);

    // Subtle twinkling stars
    for (let i = 0; i < 220; i++) {
      const s = 1 + (rnd() > 0.85 ? 1 : 0);
      g.fillStyle = `rgba(235,240,255,${0.18 + rnd() * 0.45})`;
      g.fillRect(rnd() * W, rnd() * y(9.5), s, s);
    }

    // Soft distant Baku Flame Towers landmark silhouettes (repeated cleanly across halves)
    function drawFlameTowers(cx) {
      const base = y(horizon + 0.15);
      const towers = [
        { dx: -44, w: 28, h: 155, cTop: "rgba(95,165,255,0.42)", cMid: "rgba(255,90,75,0.34)", cBot: "rgba(95,215,130,0.3)" },
        { dx: 0,   w: 34, h: 205, cTop: "rgba(95,165,255,0.5)",  cMid: "rgba(255,90,75,0.4)",  cBot: "rgba(95,215,130,0.36)" },
        { dx: 46,  w: 26, h: 138, cTop: "rgba(255,196,95,0.42)", cMid: "rgba(255,115,65,0.32)", cBot: "rgba(180,100,45,0.28)" }
      ];
      towers.forEach(tw => {
        const x = cx + tw.dx, top = base - tw.h;
        const grad = g.createLinearGradient(0, top, 0, base);
        grad.addColorStop(0, tw.cTop);
        grad.addColorStop(0.55, tw.cMid);
        grad.addColorStop(1, tw.cBot);
        g.fillStyle = "#0b0e19";
        g.beginPath();
        g.moveTo(x - tw.w * 0.55, base);
        g.quadraticCurveTo(x - tw.w * 0.6, top + tw.h * 0.45, x, top);
        g.quadraticCurveTo(x + tw.w * 0.52, top + tw.h * 0.42, x + tw.w * 0.45, base);
        g.closePath();
        g.fill();
        g.fillStyle = grad;
        g.beginPath();
        g.moveTo(x - tw.w * 0.36, base);
        g.quadraticCurveTo(x - tw.w * 0.38, top + tw.h * 0.45, x, top + 6);
        g.quadraticCurveTo(x + tw.w * 0.32, top + tw.h * 0.42, x + tw.w * 0.28, base);
        g.closePath();
        g.fill();
      });
    }
    drawFlameTowers(W * 0.26);
    drawFlameTowers(W * 0.76);

    // Three skyline layers
    function skyline(base, minH, maxH, body, lit, litChance) {
      let x = 0;
      while (x < W) {
        const w = 18 + rnd() * 62, h = (minH + rnd() * (maxH - minH)) * U, top = y(base) - h;
        g.fillStyle = body;
        g.fillRect(x, top, w, h + 2);
        if (rnd() < 0.14) g.fillRect(x + w / 2 - 1, top - 16, 2, 16);
        if (rnd() < 0.12) { g.fillStyle = "rgba(255,70,55,.88)"; g.fillRect(x + w / 2 - 1.5, top - 18, 3, 3); }
        for (let wy = top + 5; wy < y(base) - 4; wy += 5)
          for (let wx = x + 3; wx < x + w - 3; wx += 4)
            if (rnd() < litChance) { g.fillStyle = lit[rnd() * lit.length | 0]; g.fillRect(wx, wy, 2, 3); }
        x += w + rnd() * 6;
      }
    }
    skyline(horizon + 0.3, 0.4, 2.3, "#15192a", ["rgba(255,210,140,.28)", "rgba(170,200,255,.22)"], 0.1);
    skyline(horizon, 0.3, 1.6, "#0d101b", ["rgba(255,210,140,.48)", "rgba(170,200,255,.38)"], 0.14);

    const haze = g.createLinearGradient(0, y(horizon + 2.8), 0, y(horizon - 0.5));
    haze.addColorStop(0, "rgba(85,55,65,0)");
    haze.addColorStop(1, "rgba(140,80,38,.36)");
    g.fillStyle = haze;
    g.fillRect(0, y(horizon + 2.8), W, 3.3 * U);

    skyline(horizon - 0.35, 0.25, 1.1, "#07080d", ["rgba(255,205,120,.88)", "rgba(255,240,200,.76)", "rgba(140,210,255,.55)"], 0.24);

    // Subtle Caspian sea shimmer below horizon
    const sea = g.createLinearGradient(0, y(horizon - 0.2), 0, y(sill));
    sea.addColorStop(0, "#0b111c");
    sea.addColorStop(1, "#120c08");
    g.fillStyle = sea;
    g.fillRect(0, y(horizon - 0.2), W, (horizon - 0.2 - sill) * U);
    for (let i = 0; i < 180; i++) {
      g.fillStyle = `rgba(255,205,120,${0.08 + rnd() * 0.18})`;
      g.fillRect(rnd() * W, y(horizon - 0.25) + rnd() * ((horizon - sill - 0.3) * U), 8 + rnd() * 24, 1.5);
    }

    // Warm interior pendant lamp reflections on window glass
    for (let lx = 170; lx < W; lx += 340) {
      const rg = g.createRadialGradient(lx, y(11.5), 2, lx, y(11.5), 55);
      rg.addColorStop(0, "rgba(255,215,130,.22)");
      rg.addColorStop(0.5, "rgba(255,185,90,.06)");
      rg.addColorStop(1, "rgba(255,185,90,0)");
      g.fillStyle = rg;
      g.fillRect(lx - 60, y(11.5) - 60, 120, 120);
    }

    // Walnut window mullions & transom
    g.fillStyle = "#0b0603";
    for (let x = 0; x < W; x += 340) g.fillRect(x, 0, 16, H);
    g.fillRect(0, y(14), W, 12);
    const sheen = g.createLinearGradient(0, 0, W, H);
    sheen.addColorStop(0, "rgba(255,255,255,0)");
    sheen.addColorStop(0.5, "rgba(255,240,220,.035)");
    sheen.addColorStop(1, "rgba(255,255,255,0)");
    g.fillStyle = sheen;
    g.fillRect(0, 0, W, y(sill));

    // Low walnut wainscoting under windows, fading into exact fog color at the floor
    const wallGrad = g.createLinearGradient(0, y(sill), 0, H);
    wallGrad.addColorStop(0, "#2c1a0e");
    wallGrad.addColorStop(0.3, "#1f120a");
    wallGrad.addColorStop(1, hex);
    g.fillStyle = wallGrad;
    g.fillRect(0, y(sill), W, sill * U);
    g.fillStyle = "rgba(242,202,80,.28)";
    g.fillRect(0, y(sill) - 3, W, 3);

    const t = new THREE.CanvasTexture(c);
    t.wrapS = THREE.RepeatWrapping;
    t.repeat.x = 2;
    t.encoding = THREE.sRGBEncoding;
    t.anisotropy = renderer.capabilities.getMaxAnisotropy();
    return t;
  }

  const wall = new THREE.Mesh(
    new THREE.CylinderGeometry(50, 50, 22, 96, 1, true),
    new THREE.MeshBasicMaterial({ map: cityWall(), side: THREE.BackSide, fog: false, transparent: true, toneMapped: false })
  );
  wall.position.set(0, 11, 16);
  scene.add(wall);

  const camera = new THREE.PerspectiveCamera(45, 1, 0.1, 130);

  // Café Lighting: warm overhead key, cool night window rim, soft fill, plus a traveling wave point light.
  scene.add(new THREE.HemisphereLight(0xffe1b5, 0x160c06, 0.65));

  const lamp = new THREE.DirectionalLight(0xffdba0, 1.25);
  lamp.position.set(6, 14, 4);
  lamp.castShadow = true;
  lamp.shadow.mapSize.set(2048, 2048);
  lamp.shadow.bias = -0.0005;
  lamp.shadow.normalBias = 0.02;
  Object.assign(lamp.shadow.camera, { left: -26, right: 26, top: 26, bottom: -26, near: 1, far: 64 });
  scene.add(lamp, lamp.target);

  const rimLight = new THREE.DirectionalLight(0x709ce0, 0.45);
  rimLight.position.set(-10, 6, 22);
  scene.add(rimLight);

  const waveLight = new THREE.PointLight(0xffbd59, 0.85, 16, 1.8);
  scene.add(waveLight);

  // Rich woven deep emerald felt tabletop texture
  function feltTexture() {
    const c = document.createElement("canvas");
    c.width = c.height = 512;
    const g = c.getContext("2d");
    g.fillStyle = "#12412c";
    g.fillRect(0, 0, 512, 512);
    for (let i = 0; i < 22000; i++) {
      const v = Math.random() * 34 | 0;
      g.fillStyle = `rgba(${10 + v},${50 + v},${34 + v},0.28)`;
      g.fillRect(Math.random() * 512, Math.random() * 512, 1.4, 1.4);
    }
    const t = new THREE.CanvasTexture(c);
    t.wrapS = t.wrapT = THREE.RepeatWrapping;
    t.repeat.set(32, 32);
    t.encoding = THREE.sRGBEncoding;
    return t;
  }
  const table = new THREE.Mesh(
    new THREE.PlaneGeometry(160, 160),
    new THREE.MeshStandardMaterial({ map: feltTexture(), roughness: 0.94, metalness: 0.02 })
  );
  table.rotation.x = -Math.PI / 2;
  table.position.z = 16;
  table.receiveShadow = true;
  scene.add(table);

  // High-craft 256x512 ivory domino face texture with inlaid brass divider, 3D brass pin & recessed pips
  const PIPS = {
    0: [], 1: [4], 2: [0, 8], 3: [0, 4, 8], 4: [0, 2, 6, 8], 5: [0, 2, 4, 6, 8], 6: [0, 2, 3, 5, 6, 8]
  };
  const faceCache = {};
  function faceTexture(a, b) {
    const key = a + "-" + b;
    if (faceCache[key]) return faceCache[key];
    const c = document.createElement("canvas");
    c.width = 256; c.height = 512;
    const g = c.getContext("2d");

    // Warm two-step ivory gradient
    const bg = g.createLinearGradient(0, 0, 0, 512);
    bg.addColorStop(0, "#fdf9f0");
    bg.addColorStop(0.5, "#f5ebda");
    bg.addColorStop(1, "#ebe0cb");
    g.fillStyle = bg;
    g.fillRect(0, 0, 256, 512);

    // Subtle inset border frame
    g.strokeStyle = "rgba(185, 160, 120, 0.45)";
    g.lineWidth = 4;
    g.strokeRect(10, 10, 236, 492);

    // Debossed brass divider strip
    g.fillStyle = "#7a5b18";
    g.fillRect(26, 253, 204, 6);
    g.fillStyle = "#d4af37";
    g.fillRect(26, 254, 204, 3);

    // Central brass pivot rivet (çivi)
    const pin = g.createRadialGradient(125, 252, 2, 128, 256, 13);
    pin.addColorStop(0, "#fff5c8");
    pin.addColorStop(0.45, "#e0b63d");
    pin.addColorStop(1, "#6b4c10");
    g.fillStyle = pin;
    g.beginPath(); g.arc(128, 256, 13, 0, Math.PI * 2); g.fill();

    // Recessed glossy black enamel pips
    const isDoubleSix = a === 6 && b === 6;
    [[a, 0], [b, 256]].forEach(([n, y0]) => PIPS[n].forEach(k => {
      const x = 56 + (k % 3) * 72, py = y0 + 56 + (k / 3 | 0) * 72;
      if (isDoubleSix) {
        g.fillStyle = "rgba(212, 175, 55, 0.35)";
        g.beginPath(); g.arc(x, py, 23, 0, Math.PI * 2); g.fill();
      }
      g.fillStyle = "#19120e";
      g.beginPath(); g.arc(x, py, 20, 0, Math.PI * 2); g.fill();
      // Subtle specular crescent inside pip cavity
      g.fillStyle = "rgba(255, 245, 225, 0.18)";
      g.beginPath(); g.arc(x + 4, py + 5, 6, 0, Math.PI * 2); g.fill();
    }));

    const t = new THREE.CanvasTexture(c);
    t.encoding = THREE.sRGBEncoding;
    t.anisotropy = renderer.capabilities.getMaxAnisotropy();
    return (faceCache[key] = t);
  }

  const W = 0.5, H = 1.0, D = 0.14, SPACING = 0.62;
  const geo = createBeveledBox(W, H, D, 0.055, 0.015);
  const ivory = new THREE.MeshStandardMaterial({ color: 0xf0e2cc, roughness: 0.28, metalness: 0.04 });

  // S-shaped domino path winding across the table
  const path = new THREE.CatmullRomCurve3([
    [0, 0], [2.6, 5.2], [-1.9, 10.8], [2.5, 16.5], [-0.8, 22.0], [-3.1, 26.8], [0.4, 31.2]
  ].map(([x, z]) => new THREE.Vector3(x, 0, z)), false, "catmullrom", 0.5);
  const length = path.getLength();
  const N = Math.floor(length / SPACING);
  const LEAN = Math.asin((SPACING - D) / H);

  const tiles = [];
  for (let i = 0; i < N; i++) {
    const u = (i * SPACING) / length;
    const p = path.getPointAt(u), t = path.getTangentAt(u);
    const a = i === 0 ? 1 : (Math.random() * 7 | 0);
    const b = i === 0 ? 1 : (Math.random() * 7 | 0);
    const face = new THREE.MeshStandardMaterial({ map: faceTexture(a, b), roughness: 0.3, metalness: 0.03 });
    const mesh = new THREE.Mesh(geo, [face, face, ivory]);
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

  // Overhead "Dominonline" mosaic spelled in flat beveled tiles
  const WORD = "Dominonline", COLS = 80, CELL_X = 0.5, CELL_Z = 0.26, GAP = 14;
  function wordCells() {
    const g = document.createElement("canvas").getContext("2d");
    const font = "bold 100px Arial, 'Segoe UI', sans-serif";
    g.font = font;
    const widths = [...WORD].map(ch => g.measureText(ch).width);
    const w = Math.ceil(widths.reduce((a, b) => a + b + GAP, 0)) + 8, h = 130;
    g.canvas.width = w; g.canvas.height = h;
    g.font = font; g.textBaseline = "middle"; g.fillStyle = "#fff";
    let x = 4;
    [...WORD].forEach((ch, i) => { g.fillText(ch, x, h / 2); x += widths[i] + GAP; });
    const px = g.getImageData(0, 0, w, h).data;
    const sx = w / COLS, sz = sx * CELL_Z / CELL_X, cells = [];
    for (let r = 0; r < Math.floor(h / sz); r++) for (let c = 0; c < COLS; c++) {
      const pxX = Math.floor((c + 0.5) * sx), pxY = Math.floor((r + 0.5) * sz);
      if (px[(pxY * w + pxX) * 4 + 3] > 110) cells.push([c, r]);
    }
    return cells;
  }
  const cells = wordCells();
  const minR = Math.min(...cells.map(c => c[1])), maxR = Math.max(...cells.map(c => c[1]));
  const wordW = COLS * CELL_X, wordD = (maxR - minR + 1) * CELL_Z;
  const wordZ0 = path.getPointAt(1).z + 2.8;
  const wordCenter = new THREE.Vector3(0, 0, wordZ0 + wordD / 2);

  // Decorative gold-embroidered Azerbaijani carpet border mat around the final word reveal
  function feltBorderTexture() {
    const W2 = 1024, H2 = 384;
    const c = document.createElement("canvas");
    c.width = W2; c.height = H2;
    const g = c.getContext("2d");
    g.clearRect(0, 0, W2, H2);

    // Subtle deep emerald felt center vignette
    g.fillStyle = "rgba(13, 52, 34, 0.72)";
    g.fillRect(18, 18, W2 - 36, H2 - 36);

    // Outer double gold lines
    g.strokeStyle = "#d4af37";
    g.lineWidth = 4;
    g.strokeRect(18, 18, W2 - 36, H2 - 36);
    g.strokeStyle = "rgba(242, 202, 80, 0.55)";
    g.lineWidth = 2;
    g.strokeRect(42, 42, W2 - 84, H2 - 84);

    // Repeating Azerbaijani diamond motif along border channel
    g.fillStyle = "#e7be45";
    function diamond(cx, cy, rx, ry) {
      g.beginPath();
      g.moveTo(cx, cy - ry);
      g.lineTo(cx + rx, cy);
      g.lineTo(cx, cy + ry);
      g.lineTo(cx - rx, cy);
      g.closePath();
      g.fill();
      g.fillStyle = "#12412c";
      g.beginPath();
      g.moveTo(cx, cy - ry * 0.42);
      g.lineTo(cx + rx * 0.42, cy);
      g.lineTo(cx, cy + ry * 0.42);
      g.lineTo(cx - rx * 0.42, cy);
      g.closePath();
      g.fill();
      g.fillStyle = "#e7be45";
    }
    for (let x = 58; x <= W2 - 58; x += 32) {
      diamond(x, 30, 9, 6);
      diamond(x, H2 - 30, 9, 6);
    }
    for (let y = 58; y <= H2 - 58; y += 30) {
      diamond(30, y, 6, 9);
      diamond(W2 - 30, y, 6, 9);
    }

    const t = new THREE.CanvasTexture(c);
    t.encoding = THREE.sRGBEncoding;
    t.anisotropy = renderer.capabilities.getMaxAnisotropy();
    return t;
  }

  const borderMat = new THREE.MeshStandardMaterial({
    map: feltBorderTexture(),
    transparent: true,
    opacity: 0,
    roughness: 0.9,
    metalness: 0.15,
    polygonOffset: true,
    polygonOffsetFactor: -1
  });
  const borderPlane = new THREE.Mesh(new THREE.PlaneGeometry(wordW + 5.6, wordD + 4.4), borderMat);
  borderPlane.rotation.x = -Math.PI / 2;
  borderPlane.position.set(wordCenter.x, 0.005, wordCenter.z);
  borderPlane.receiveShadow = true;
  scene.add(borderPlane);

  const flatGeo = createBeveledBox(CELL_X * 0.94, CELL_Z * 0.92, 0.075, 0.025, 0.008);
  flatGeo.rotateX(-Math.PI / 2); // +Z face becomes +Y top face
  const VARIANTS = 5;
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
  const wordMeshes = groups.map((list, idx) => {
    const tex = faceTexture(idx === 4 ? 6 : (Math.random() * 7 | 0), idx === 4 ? 6 : (Math.random() * 7 | 0)).clone();
    tex.center.set(0.5, 0.5);
    tex.rotation = Math.PI / 2;
    tex.needsUpdate = true;
    const face = new THREE.MeshStandardMaterial({ map: tex, roughness: 0.3, metalness: 0.03 });
    const m = new THREE.InstancedMesh(flatGeo, [face, face, ivory], Math.max(1, list.length));
    m.count = list.length;
    m.castShadow = m.receiveShadow = true;
    m.instanceMatrix.setUsage(THREE.DynamicDrawUsage);
    list.forEach(t => { t.mesh = m; });
    scene.add(m);
    return m;
  });
  const dummy = new THREE.Object3D();

  // Warm floating golden café dust motes
  function dustTexture() {
    const c = document.createElement("canvas");
    c.width = c.height = 32;
    const g = c.getContext("2d");
    const rg = g.createRadialGradient(16, 16, 0, 16, 16, 16);
    rg.addColorStop(0, "rgba(255,228,150,1)");
    rg.addColorStop(0.45, "rgba(242,202,80,0.4)");
    rg.addColorStop(1, "rgba(242,202,80,0)");
    g.fillStyle = rg;
    g.fillRect(0, 0, 32, 32);
    return new THREE.CanvasTexture(c);
  }
  const DUST_COUNT = mobile ? 45 : 85;
  const dustPos = new Float32Array(DUST_COUNT * 3);
  const dustPhase = new Float32Array(DUST_COUNT);
  for (let i = 0; i < DUST_COUNT; i++) {
    dustPos[i * 3] = (Math.random() - 0.5) * 14;
    dustPos[i * 3 + 1] = 0.4 + Math.random() * 5.2;
    dustPos[i * 3 + 2] = Math.random() * 34;
    dustPhase[i] = Math.random() * Math.PI * 2;
  }
  const dustGeo = new THREE.BufferGeometry();
  dustGeo.setAttribute("position", new THREE.BufferAttribute(dustPos, 3));
  const dustMat = new THREE.PointsMaterial({
    map: dustTexture(),
    size: 0.18,
    transparent: true,
    opacity: 0.48,
    depthWrite: false,
    blending: THREE.AdditiveBlending
  });
  const dust = new THREE.Points(dustGeo, dustMat);
  scene.add(dust);

  const clamp01 = x => Math.max(0, Math.min(1, x));
  const smooth = (a, b, x) => { const t = clamp01((x - a) / (b - a)); return t * t * (3 - 2 * t); };

  const story = document.querySelector(".story");
  function scrollProgress() {
    const max = story.offsetHeight - window.innerHeight;
    return max > 0 ? clamp01(window.scrollY / max) : 0;
  }

  // Interactive clickable chapter dots in the right progress rail
  const sections = Array.from(story.querySelectorAll("section"));
  const dots = document.getElementById("progress");
  dots.innerHTML = sections.map((s, idx) => {
    const label = (s.dataset.label || ("Bölmə " + (idx + 1))).replace(/"/g, "&quot;");
    return `<button type="button" data-label="${label}" aria-label="${label}"></button>`;
  }).join("");
  Array.from(dots.children).forEach((btn, i) => {
    btn.onclick = () => sections[i].scrollIntoView({ behavior: "smooth", block: "start" });
  });
  function updateDots() {
    const mid = window.scrollY + window.innerHeight * 0.5;
    sections.forEach((s, i) => {
      const active = mid >= s.offsetTop && mid < s.offsetTop + s.offsetHeight;
      dots.children[i].classList.toggle("on", active);
      dots.children[i].setAttribute("aria-current", active ? "step" : "false");
    });
  }

  // Subtle damped desktop pointer parallax
  let ptrX = 0, ptrY = 0, curPtrX = 0, curPtrY = 0;
  if (!mobile) {
    window.addEventListener("pointermove", e => {
      ptrX = (e.clientX / window.innerWidth - 0.5) * 2;
      ptrY = (e.clientY / window.innerHeight - 0.5) * 2;
    }, { passive: true });
  }

  let shown = 0;
  const camPos = new THREE.Vector3(), look = new THREE.Vector3();
  const up = new THREE.Vector3(0, 1, 0), side = new THREE.Vector3();
  const chasePos = new THREE.Vector3(), chaseLook = new THREE.Vector3();
  const topPos = new THREE.Vector3(), topLook = new THREE.Vector3();
  let topHeight = 24;

  function fitWord() {
    const vf = camera.fov * Math.PI / 180;
    const hf = 2 * Math.atan(Math.tan(vf / 2) * camera.aspect);
    const portrait = camera.aspect < 1;
    topHeight = Math.max(12, (wordW * (portrait ? 0.64 : 0.58)) / Math.tan(hf / 2), (wordD * 1.45) / Math.tan(vf / 2));
    const shift = topHeight * Math.tan(vf / 2) * (portrait ? 0.54 : 0.35);
    topLook.copy(wordCenter).setZ(wordCenter.z + shift);
    topPos.set(wordCenter.x, topHeight, topLook.z + topHeight * (portrait ? 0.2 : 0.3));
    camera.far = topHeight * 2 + 65;
  }

  function placeWord(p) {
    const drop = smooth(0.83, 0.98, p);
    borderMat.opacity = smooth(0.82, 0.94, p);
    word.forEach(t => {
      const k = clamp01((drop * 1.75 - t.d) / 0.6);
      if (k <= 0) dummy.scale.setScalar(0);
      else {
        const e = 1 - k;
        dummy.scale.setScalar(1);
        dummy.position.set(t.x, 0.04 + e * e * 7, t.z);
        dummy.rotation.set(e * t.rx, e * t.ry, e * t.rz);
      }
      dummy.updateMatrix();
      t.mesh.setMatrixAt(t.slot, dummy.matrix);
    });
    wordMeshes.forEach(m => { m.instanceMatrix.needsUpdate = true; });
  }

  function place(p, timeSec) {
    const fall = smooth(0.03, 0.85, p);
    const front = fall * (N + 1.5);
    tiles.forEach((t, i) => {
      const k = clamp01((front - i) / 1.6);
      let rotX = k * k * t.lean;
      // Subtle living micro-breath on hero tile while sitting at top of page
      if (i === 0 && p < 0.01) rotX += Math.sin(timeSec * 2.1) * 0.014 * (1 - p / 0.01);
      t.pivot.rotation.x = rotX;
    });

    const fi = Math.min(N - 1, Math.max(0, front - 1));
    const u = (fi * SPACING) / length;
    const target = path.getPointAt(u), tan = path.getTangentAt(u);
    side.crossVectors(up, tan).normalize();
    const sway = Math.sin(p * Math.PI * 3.2) * 1.2;

    chasePos.copy(target).addScaledVector(tan, -1.65).addScaledVector(side, 3.05 + sway).setY(1.7 + p * 0.85);
    chaseLook.copy(target).addScaledVector(tan, 1.25).setY(0.75);

    placeWord(p);
    const reveal = smooth(0.81, 0.98, p);
    scene.fog.near = 14 + reveal * topHeight * 0.8;
    scene.fog.far = 44 + reveal * topHeight * 1.6;

    wall.material.opacity = 1 - reveal;
    wall.visible = reveal < 0.999;

    camPos.lerpVectors(chasePos, topPos, reveal);
    look.lerpVectors(chaseLook, topLook, reveal);

    curPtrX += (ptrX - curPtrX) * 0.06;
    curPtrY += (ptrY - curPtrY) * 0.06;
    const damp = 1 - reveal * 0.65;
    camera.position.set(
      camPos.x + curPtrX * 0.24 * damp,
      camPos.y - curPtrY * 0.12 * damp,
      camPos.z
    );
    camera.lookAt(look);

    lamp.position.set(camPos.x + 6, 14, camPos.z + 4);
    lamp.target.position.copy(look);
    waveLight.position.set(target.x + side.x * 0.6, 2.2, target.z + side.z * 0.6);
    waveLight.intensity = 0.85 * (1 - reveal * 0.7);

    // Gentle upward drift on warm café dust motes
    const posAttr = dustGeo.attributes.position;
    for (let i = 0; i < DUST_COUNT; i++) {
      let dy = posAttr.getY(i) + 0.004;
      if (dy > 5.6) dy = 0.4;
      posAttr.setY(i, dy);
      posAttr.setX(i, posAttr.getX(i) + Math.sin(timeSec * 0.6 + dustPhase[i]) * 0.0018);
    }
    posAttr.needsUpdate = true;
    dustMat.opacity = 0.48 * (1 - reveal * 0.75);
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
  const start = performance.now();
  (function frame(now) {
    const target = scrollProgress();
    shown += (target - shown) * 0.085;
    if (Math.abs(target - shown) < 1e-4) shown = target;
    place(shown, (now - start) * 0.001);
    renderer.render(scene, camera);
    requestAnimationFrame(frame);
  })(start);
})();
