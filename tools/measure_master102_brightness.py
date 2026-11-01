"""Compare fixed screenshot ROIs; encoded screen luma, not hardware luminance."""
from PIL import Image, ImageStat
import json, pathlib
root=pathlib.Path(__file__).resolve().parents[1]
before=root/'Saved/Master10_0/Rendered-20261021T181901Z-de5b91400c4740c3a459a25eab08c5b8/Screens'
runs=sorted((root/'Saved/Master10_2').glob('Rendered-*'),key=lambda p:p.stat().st_mtime)
after=runs[-1]/'Screens'
names=['Menu_1280x720_Lounge.png','Gameplay_1280x720_Table.png','Gameplay_1280x720_LeftSeat.png','Gameplay_1280x720_RightSeat.png','Detail_1280x720_CafeEnvironment.png','Detail_1280x720_HeroTable.png']
def measure(path):
    with Image.open(path) as image:
        crop=image.convert('RGB').crop((320,150,960,500))
        luma=crop.convert('L',(0.2126,0.7152,0.0722,0))
        histogram=luma.histogram();pixels=sum(histogram)
        return {'meanEncodedLuma':round(ImageStat.Stat(luma).mean[0],2),
                'nearWhitePercent':round(sum(histogram[250:])*100/pixels,3),
                'nearBlackPercent':round(sum(histogram[:16])*100/pixels,3)}
comparisons=[]
for name in names:
    a,b=measure(before/name),measure(after/name)
    comparisons.append({'file':name,'before':a,'after':b,'meanRatio':round(b['meanEncodedLuma']/max(a['meanEncodedLuma'],.01),3)})
result={'scope':'Win64 D3D11 fixed central ROI (320,150)-(960,500); encoded Rec709 luma, not HONOR panel brightness or Android render proof','before':str(before),'after':str(after),'comparisons':comparisons}
(after.parent/'brightness-comparison.json').write_text(json.dumps(result,indent=2),encoding='utf-8')
print(json.dumps(result,indent=2))
