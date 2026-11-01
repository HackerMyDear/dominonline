"""Original deterministic 512px walnut, lime plaster and timber floor texture source."""
import math,random
from pathlib import Path
from PIL import Image
root=Path(__file__).resolve().parents[3];folder=root/'ArtSource/Blender/Textures/VisualGap';folder.mkdir(parents=True,exist_ok=True)
rng=random.Random(101)
for name in ('Walnut','Plaster','Floor'):
    im=Image.new('RGB',(512,512));pixels=[]
    for y in range(512):
        for x in range(512):
            noise=rng.uniform(-1,1)
            if name=='Plaster':
                v=.94+.010*math.sin(x*.064+math.sin(y*.029))+.004*math.sin(y*.13)+noise*.018
                rgb=(165*v,158*v,144*v)
            else:
                xx=x+(y//128)*71 if name=='Floor' else x
                flow=math.sin(xx*.034)*7+math.sin(xx*.097)*2
                ring=.35*math.sin(y*.16+flow*.14)+.10*math.sin(y*.55+flow*.16)
                v=.88+.07*ring+.035*math.sin(y*.022+math.sin(xx*.024)*.3)+noise*.014
                if name=='Floor' and (y%128<3 or (x+(y//128)*131)%512<2):v*=.55
                rgb=(151*v,96*v,54*v)
            pixels.append(tuple(max(0,min(255,round(c))) for c in rgb))
    im.putdata(pixels);im.save(folder/('T_V2_Gap'+name+'.png'))
print('ORIGINAL_SURFACES_READY')
