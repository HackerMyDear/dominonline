// Lists every 3D model under ArtSource for the local asset gallery (tools/asset-gallery/index.html).
const fs = require('fs'), path = require('path');
const root = path.resolve(__dirname, '../..');
const exts = new Set(['.glb', '.gltf', '.fbx', '.obj']);
const out = [];
(function walk(dir) {
  for (const e of fs.readdirSync(dir, { withFileTypes: true })) {
    const p = path.join(dir, e.name);
    if (e.isDirectory()) { if (!/^(__pycache__|Working|Textures|Audio)$/.test(e.name)) walk(p); continue; }
    const ext = path.extname(e.name).toLowerCase();
    if (!exts.has(ext)) continue;
    const rel = path.relative(root, p).split(path.sep).join('/');
    out.push({ path: rel, name: e.name, group: path.dirname(rel).replace(/^ArtSource\/(Blender\/Exports\/)?/, ''),
      ext: ext.slice(1), mb: +(fs.statSync(p).size / 1048576).toFixed(1), rejected: /^rejected_/.test(e.name) });
  }
})(path.join(root, 'ArtSource'));
// Character skin + face images live in separate PNGs that Unreal materials apply; find the matching one.
const findPng = (dir, re) => { try { const f = fs.readdirSync(path.join(root, dir)).find(n => re.test(n)); return f && dir + '/' + f; } catch { return null; } };
for (const m of out) {
  const role = (m.name.match(/(Elder|Mature|Young)/) || [])[1];
  if (!role || m.ext !== 'fbx' || /^A_/.test(m.name)) continue;
  const re = new RegExp('^T_.*' + role + '_Skin\.png$');
  m.skin = findPng(path.dirname(m.path), re)
    || findPng('ArtSource/Blender/Exports/Characters/VisualGapClosure', re)
    || findPng('ArtSource/Blender/Exports/Characters/ReferencePolish', re)
    || findPng('ArtSource/Blender/Exports/Characters/FinalP0Closure2', re);
}
for (const m of out) {
  const c = 'tools/asset-gallery/cache/' + m.path.replace(/[\/:]/g, '_') + '.glb';
  if (fs.existsSync(path.join(root, c))) m.preview = c;
}
out.sort((a, b) => a.group.localeCompare(b.group) || a.name.localeCompare(b.name));
fs.writeFileSync(path.join(__dirname, 'manifest.json'), JSON.stringify(out));
console.log(out.length + ' models');
