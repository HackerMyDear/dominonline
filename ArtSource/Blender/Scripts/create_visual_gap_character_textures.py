"""Local derivative skin/normal atlases; no network, no original-source writes."""
from pathlib import Path
from PIL import Image,ImageFilter,ImageDraw
import math,json
root=Path.cwd();out=root/'ArtSource/Blender/Exports/Characters/VisualGapClosure';out.mkdir(parents=True,exist_ok=True)
base=Image.open(root/'ArtSource/Blender/Exports/Characters/Final/T_V2_OpponentSkinAtlas.png').convert('RGB')
def region(x,y):
    # Positions in the original head texture converted to the baked UV1 chart.
    return (x*.66+.01, 1-(1-y)*.66-.01)
for kind in ('Elder','Mature','Young'):
    img=base.copy();pix=img.load();original=base.load()
    for y in range(1024):
        for x in range(700):
            u=(x/1024-.01)/.66;v=1-(1-y/1024-.01)/.66
            if kind=='Mature' and .08<u<.92 and .035<v<.28:
                # The source map includes painted buzz-cut fibres. Remove
                # those fibres on the exposed crown of the receding identity.
                red,green,blue=original[x,y]
                fibre=max(0,min(1,(145-green)/85))
                pix[x,y]=tuple(round(c*(1-fibre)+t*fibre) for c,t in zip((red,green,blue),(216,158,135)))
                continue
            if not .20<u<.80 or not .42<v<.67:continue
            red,green,blue=original[x,y]
            # The beard is dark fibre over lighter skin. Change fibre pixels
            # only; avoid eyes, lips and skin. The grayscale mask stays local.
            fibre=max(0,min(1,(135-green)/80))
            edge=min(1,max(0,(v-.42)/.035),max(0,(.67-v)/.04),max(0,(u-.20)/.06),max(0,(.80-u)/.06))
            if kind=='Elder':
                target=(153,151,140);blend=fibre*edge*.90
            else:
                # Mature retains the short upper-lip moustache; Young keeps a
                # lighter, short stubble texture rather than flat plastic skin.
                moustache=.37<u<.63 and .455<v<.51
                if kind=='Mature' and moustache:continue
                target=(226,157,130);blend=fibre*edge*(.88 if kind=='Young' else .95)
            pix[x,y]=tuple(round(c*(1-blend)+t*blend) for c,t in zip((red,green,blue),target))
    if kind=='Elder':
        # Small low-contrast age cues, following the forehead/eye UV layout.
        draw=ImageDraw.Draw(img)
        for position in (.315,.335,.354):
            points=[tuple(round(t*1024) for t in region(.35+i*.015,position+.002*math.cos(i*.6))) for i in range(21)]
            draw.line(points,fill=(192,132,111),width=1)
    img.save(out/f'T_V2_{kind}_Skin.png')
normal=Image.new('RGB',(1024,1024),(128,128,255))
source=root/'ArtSource/Fab/Characters/CartoonGameMan/free_cartoon_game_man_character_rigged/textures'
normal.paste(Image.open(source/'Std_Skin_Head_Normal.png').convert('RGB').resize((676,676),Image.Resampling.LANCZOS),(10,338))
normal.paste(Image.open(source/'Std_Skin_Arm_Normal.png').convert('RGB').resize((307,307),Image.Resampling.LANCZOS),(706,10))
normal.save(out/'T_V2_OpponentNormalAtlas.png')
(out/'texture_gap_manifest.json').write_text(json.dumps({'skin_maps':['T_V2_Elder_Skin','T_V2_Mature_Skin','T_V2_Young_Skin'],'dimensions':[1024,1024],'normal_map':'T_V2_OpponentNormalAtlas','normal_uv_channel':1,'source_files_preserved':True},indent=2))
print('VISUAL_GAP_CHARACTER_TEXTURES_COMPLETE')
