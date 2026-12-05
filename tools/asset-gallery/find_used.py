"""Marks which ArtSource models are in the game.
imported: a Content .uasset records the model file as its import source.
used:     that Content package is referenced by game code, config, a map or another asset."""
import os, re, json, sys
root = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
content = os.path.join(root, 'Content')
pkgs = {}   # package path (/Game/...) -> file
for dp, _, fs in os.walk(content):
    for f in fs:
        if f.endswith(('.uasset', '.umap')):
            p = os.path.join(dp, f)
            rel = os.path.relpath(p, content).replace(os.sep, '/')
            pkgs['/Game/' + rel.rsplit('.', 1)[0]] = p
src_re = re.compile(rb'[\w\-./\: ]{3,260}?\.(?:fbx|glb|gltf|obj)', re.I)
imports = {}  # source basename (lower) -> [package]
blobs = {}
for pkg, p in pkgs.items():
    b = open(p, 'rb').read(); blobs[pkg] = b
    for m in set(src_re.findall(b)):
        name = os.path.basename(m.decode('latin1').replace(chr(92), '/')).lower()
        imports.setdefault(name, []).append((pkg, m.decode('latin1')))
code = ''
for d in ('Source', 'Config'):
    for dp, _, fs in os.walk(os.path.join(root, d)):
        for f in fs:
            if f.endswith(('.cpp', '.h', '.ini', '.inl', '.cs')):
                code += open(os.path.join(dp, f), encoding='utf-8', errors='ignore').read()
game_re = re.compile(rb'/Game/[A-Za-z0-9_/\-]+')
edges = {pkg: {m.decode().split('.')[0] for m in game_re.findall(b)} & pkgs.keys() for pkg, b in blobs.items()}
# Roots: packages named in game code/config (maps, widgets, meshes loaded by path).
roots = {m.split('.')[0] for m in re.findall(r'/Game/[A-Za-z0-9_/\-]+', code)} & pkgs.keys()
# Code also builds paths from a folder plus a name ("/Game/.../Meshes/" + Key, "SK_V2_Seated_" + Role).
folders = {m for m in re.findall(r'/Game/[A-Za-z0-9_/\-]+/(?=["\'])', code)}
prefixes = {m for m in re.findall(r'"([A-Z]{1,3}_[A-Za-z0-9_]+_)"', code)}
for pkg in pkgs:
    short = pkg.rsplit('/', 1)[1]
    if any(pkg.startswith(f) for f in folders) or re.search(r'\b' + re.escape(short) + r'\b', code) \
            or any(short.startswith(p) and pkg.rsplit('/', 1)[0] + '/' in code for p in prefixes):
        roots.add(pkg)
reach, stack = set(roots), list(roots)
while stack:
    for n in edges.get(stack.pop(), ()):
        if n not in reach: reach.add(n); stack.append(n)
print('roots', len(roots), 'reachable packages', len(reach), 'of', len(pkgs))
def referenced(pkg):
    return 'oyunda' if pkg in reach else None
man_path = os.path.join(os.path.dirname(__file__), 'manifest.json')
items = json.load(open(man_path, encoding='utf-8'))
for it in items:
    hits = imports.get(it['name'].lower(), [])
    # prefer an import whose recorded path ends with this file's folder + name
    tail = '/'.join(it['path'].lower().split('/')[-2:])
    exact = [h for h in hits if h[1].replace(chr(92), '/').lower().endswith(tail)]
    chosen = exact
    it.pop('imported', None); it.pop('used', None); it.pop('ue', None)
    if chosen:
        it['imported'] = True
        it['ue'] = sorted({h[0] for h in chosen})[:4]
        how = [r for r in (referenced(p) for p in it['ue']) if r]
        if how: it['used'] = how[0]
json.dump(items, open(man_path, 'w', encoding='utf-8'))
print('imported', sum(1 for i in items if i.get('imported')), 'used', sum(1 for i in items if i.get('used')), 'of', len(items))
