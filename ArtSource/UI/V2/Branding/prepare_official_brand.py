"""Deterministic derivatives of the supplied PNG; no generated/repainted artwork.
Run with the bundled Python (Pillow + numpy). Original bytes are preserved.
"""
from pathlib import Path
from collections import deque
import hashlib, json, shutil
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ROOT=Path(__file__).resolve().parents[4]
HERE=Path(__file__).resolve().parent
SOURCE=Path(r'C:\Users\Senan Ehmedov\Downloads\Azərbaycan üslubunda ikiqat bir dominolu emblem.png')
ORIGINAL=HERE/'Original'/'Dominonline_Official_Original.png'

def save_new(image,path,**kwargs):
    path.parent.mkdir(parents=True,exist_ok=True)
    image.save(path,**kwargs)

def main():
    HERE.mkdir(parents=True,exist_ok=True); ORIGINAL.parent.mkdir(parents=True,exist_ok=True)
    if ORIGINAL.exists() and ORIGINAL.read_bytes()!=SOURCE.read_bytes():
        raise RuntimeError('A different canonical original already exists; refusing replacement.')
    if not ORIGINAL.exists(): shutil.copyfile(SOURCE,ORIGINAL)
    rgb=np.asarray(Image.open(ORIGINAL).convert('RGB'));h,w,_=rgb.shape
    # Remove only low-chroma bright checkerboard connected to the exterior.
    # Interior ivory domino faces, eyes, gold highlights and text stay intact.
    candidate=(rgb.max(2).astype(int)-rgb.min(2)<38)&(rgb.min(2)>118)
    seen=np.zeros((h,w),bool);q=deque()
    # Observed checkerboard hole enclosed by the original hookah hose.
    # It is not connected to the image border, so seed that background too.
    for x,y in [(1158,515)]:
        if not candidate[y,x]:raise RuntimeError('Background seed no longer matches the supplied artwork.')
        seen[y,x]=True;q.append((x,y))
    for x in range(w):
        for y in (0,h-1):
            if candidate[y,x]:seen[y,x]=True;q.append((x,y))
    for y in range(h):
        for x in (0,w-1):
            if candidate[y,x] and not seen[y,x]:seen[y,x]=True;q.append((x,y))
    while q:
        x,y=q.popleft()
        for xx,yy in ((x-1,y),(x+1,y),(x,y-1),(x,y+1)):
            if 0<=xx<w and 0<=yy<h and candidate[yy,xx] and not seen[yy,xx]:
                seen[yy,xx]=True;q.append((xx,yy))
    alpha=Image.fromarray(np.uint8(~seen)*255).filter(ImageFilter.GaussianBlur(.45))
    # The faint white hookah steam is flattened into the checkerboard. Retain
    # its supplied pixels along the observed curve rather than repaint it.
    steam=Image.new('L',(w,h));draw=ImageDraw.Draw(steam)
    points=[(1082,278),(1095,254),(1119,233),(1140,212),(1143,195),(1129,181),(1110,168),(1098,152),(1099,135),(1113,116),(1132,99),(1151,83)]
    draw.line(points,fill=145,width=9,joint='curve')
    steam=steam.filter(ImageFilter.GaussianBlur(3))
    a=np.maximum(np.asarray(alpha),np.asarray(steam)).astype('uint8')
    rgba=Image.fromarray(np.dstack((rgb,a)),'RGBA')
    save_new(rgba,HERE/'Dominonline_Official_Transparent.png')
    ui=rgba.resize((1024,1024),Image.Resampling.LANCZOS)
    save_new(ui,HERE/'T_Official_Dominonline.png',optimize=True)
    # Small-size crop keeps the exact central double-one domino and gold rim.
    crop=rgba.crop((435,441,952,805))
    square=Image.new('RGBA',(512,512));scaled=crop.resize((476,335),Image.Resampling.LANCZOS)
    square.alpha_composite(scaled,(18,88))
    save_new(square,HERE/'Dominonline_Icon_Foreground.png')
    background=Image.new('RGBA',(512,512),(26,26,26,255));background.alpha_composite(square)
    android=ROOT/'Build/Android/res'
    for density,size in [('ldpi',36),('mdpi',48),('hdpi',72),('xhdpi',96),('xxhdpi',144),('xxxhdpi',192)]:
        save_new(background.resize((size,size),Image.Resampling.LANCZOS),android/f'drawable-{density}'/'icon.png')
        # Android adaptive layers use 108 dp. Keep the 66 dp center safe area.
        edge=round(size*108/48);fg=Image.new('RGBA',(edge,edge))
        scaled=square.resize((round(edge*66/108),)*2,Image.Resampling.LANCZOS)
        fg.alpha_composite(scaled,((edge-scaled.width)//2,(edge-scaled.height)//2))
        save_new(fg,android/f'drawable-{density}'/'dominonline_icon_foreground.png')
    save_new(background.resize((48,48),Image.Resampling.LANCZOS),android/'drawable'/'icon.png')
    ico=ROOT/'Build/Windows/Application.ico';ico.parent.mkdir(parents=True,exist_ok=True)
    background.save(ico,format='ICO',sizes=[(n,n) for n in (16,24,32,48,64,128,256)])
    preview=Image.new('RGBA',(1254,1254),(26,26,26,255));preview.alpha_composite(rgba)
    save_new(preview,HERE/'Official_Logo_Dark_Preview.png')
    manifest={'canonical_sha256':hashlib.sha256(ORIGINAL.read_bytes()).hexdigest(),'source_dimensions':[w,h],
      'source_mode':'RGB','source_has_alpha':False,'checkerboard_baked_into_source':True,
      'mask_method':'border-connected low-chroma checker removal; subpixel edge soften; observed steam curve retention',
      'steam_limitation':'Flattened faint steam cannot have its original alpha recovered exactly; its original RGB is retained with an estimated soft alpha.',
      'opaque_pixels':int((a==255).sum()),'transparent_pixels':int((a==0).sum()),'soft_pixels':int(((a>0)&(a<255)).sum()),
      'artwork_rgb_unchanged_at_source_resolution':bool(np.array_equal(np.asarray(rgba)[:,:,:3],rgb)),
      'ui_dimensions':[1024,1024],'icon_crop':[435,441,952,805],'windows_icon_sizes':[16,24,32,48,64,128,256]}
    (HERE/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf8')
    print(json.dumps(manifest))

if __name__=='__main__':main()
