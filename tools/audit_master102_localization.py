"""Static catalogue coverage of directly authored localization calls; no player data."""
import json, pathlib, re, sys
root = pathlib.Path(__file__).resolve().parents[1]
source = root / 'Source/Dominonline'
quoted = r'TEXT\("((?:\\.|[^"\\])*)"\)'
pairs = re.findall(r'\{'+quoted+r',\s*'+quoted+r'\}', (source/'DominoTextCatalog.inl').read_text(encoding='utf-8-sig'))
known = {value for pair in pairs for value in pair}
missing = {}
for path in source.glob('*.cpp'):
    if path.name.endswith('Test.cpp') or 'Fixture' in path.name: continue
    text = path.read_text(encoding='utf-8-sig')
    for match in re.finditer(r'DominoText::(?:Text|String|Format)\(\s*'+quoted, text):
        value = match.group(1)
        if value not in known and re.search(r'[A-Za-zƏəĞğİıÖöŞşÜüÇç]', value) and not value.startswith('/'):
            missing.setdefault(value, []).append(f'{path.name}:{text[:match.start()].count(chr(10))+1}')
result = {'scope': 'Direct authored DominoText calls; excludes player input, IDs, test fixtures and runtime templates',
          'catalogueEntries': len(pairs), 'missingCount': len(missing), 'missing': missing}
keys={}
conflicts={}
for english,az in pairs:
    for key in (english,az):
        if key in keys and keys[key]!=(english,az): conflicts[key]=[keys[key],(english,az)]
        keys[key]=(english,az)
result['ambiguousKeys']=conflicts
out = root/'Saved/Master10_2/localization-audit.json'
out.parent.mkdir(parents=True,exist_ok=True)
out.write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf-8')
print(json.dumps(result,ensure_ascii=False,indent=2))
if '--all' in sys.argv:
    candidates={}
    for path in source.glob('*.cpp'):
        if 'Test' in path.name or not any(k in path.name for k in ('Widget','Menu','HUD','AccountTypes','FriendRoomTypes','Initial13PointRule')): continue
        for value in re.findall(quoted,path.read_text(encoding='utf-8-sig')):
            if value not in known and ' ' in value and re.search(r'[A-Za-zƏəĞğİıÖöŞşÜüÇç]',value):
                candidates.setdefault(value,[]).append(path.name)
    (out.parent/'localization-candidates.json').write_text(json.dumps(candidates,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(candidates,ensure_ascii=False,indent=2))
