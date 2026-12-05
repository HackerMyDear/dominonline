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
out.sort((a, b) => a.group.localeCompare(b.group) || a.name.localeCompare(b.name));
fs.writeFileSync(path.join(__dirname, 'manifest.json'), JSON.stringify(out));
console.log(out.length + ' models');
