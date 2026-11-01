"""Original geometric woven carpet and reproducible static serif font instance."""
from pathlib import Path
import sys, math, hashlib, json
from PIL import Image
root=Path(__file__).resolve().parents[3]
sys.path.insert(0,str(root/'Saved/Validation/FinalProductPass/python_deps'))
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont
fontdir=root/'ArtSource/Fonts/CormorantGaramond'
source=fontdir/'CormorantGaramond[wght].ttf'
font=instantiateVariableFont(TTFont(source),{'wght':700},inplace=False)
font.save(fontdir/'CormorantGaramond-Bold.ttf')
(fontdir/'provenance.json').write_text(json.dumps({'source':'https://github.com/google/fonts/tree/main/ofl/cormorantgaramond','source_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),'license':'SIL Open Font License 1.1; see OFL.txt','instance_weight':700},indent=2))
size=512;im=Image.new('RGB',(size,size));pixels=im.load()
for y in range(size):
    for x in range(size):
        u=(x+.5)/size;v=(y+.5)/size;edge=min(u,v,1-u,1-v)
        color=(68,24,22)
        if edge<.025:color=(23,36,33)
        elif edge<.039:color=(139,105,59)
        elif edge<.13:
            a=u if min(v,1-v)<min(u,1-u) else v
            d=abs((a*18)%1-.5)+abs((edge-.083)/.047)
            color=(167,127,75) if d<.57 else (25,48,45)
        elif edge<.142:color=(139,105,59)
        else:
            # Three stepped medallions, rosettes and contrasting woven knots.
            cx=.5;cy=.24 if v<.37 else .5 if v<.63 else .76
            dx=abs(u-cx);dy=abs(v-cy)
            d=dx+dy*1.15
            if d<.22:color=(130,84,47)
            if d<.19:color=(23,46,43)
            if d<.16:color=(147,112,68)
            if d<.128:color=(85,30,24)
            if d<.09:color=(27,52,45)
            if d<.047:color=(170,137,85)
            if .18<abs(u-.5)<.31 and abs((v*12)%1-.5)+abs((u*10)%1-.5)<.28:color=(141,101,62)
        weave=.9+.1*((x+y)%2)+.045*math.sin(x*2.4)*math.sin(y*1.9)
        pixels[x,y]=tuple(min(255,int(c*weave)) for c in color)
dest=root/'ArtSource/Blender/Textures/T_V2_WovenCarpet.png';im.save(dest)
print(dest)
