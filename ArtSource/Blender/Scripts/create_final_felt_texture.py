"""Deterministic 512px weave + restrained woven border mask; one packed RGB map."""
import math, struct, zlib
from pathlib import Path
size=512
rows=[]
for y in range(size):
    row=[]
    for x in range(size):
        u=(x+.5)/size; v=(y+.5)/size
        distance=min(u,v,1-u,1-v)
        noise=((x*17+y*31+x*y*7)%17)-8
        weave=222 + noise + (6 if (x%4<2)==(y%4<2) else -5)
        gold=0
        if .035<distance<.039 or .075<distance<.078: gold=190
        if .044<distance<.070:
            t=(u if min(v,1-v)<min(u,1-u) else v)*24
            diamond=abs((t%1)-.5)*2 + abs((distance-.057)/.013)
            if .70<diamond<.98: gold=165
            if diamond<.15: gold=180
        # Small corner rosettes give detail without a large visual logo on the board.
        for cx,cy in ((.07,.07),(.93,.07),(.07,.93),(.93,.93)):
            dx=u-cx;dy=v-cy;r=math.hypot(dx,dy)
            if r<.032:
                petal=.020+.006*math.cos(math.atan2(dy,dx)*8)
                if abs(r-petal)<.002: gold=205
        row.extend((max(0,min(255,weave)),gold,235))
    rows.append(b'\x00'+bytes(row))
def chunk(kind,data):
    return struct.pack('>I',len(data))+kind+data+struct.pack('>I',zlib.crc32(kind+data)&0xffffffff)
png=b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',size,size,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(b''.join(rows),9))+chunk(b'IEND',b'')
out=Path(__file__).resolve().parents[3]/'ArtSource/Blender/Textures/T_V2_HeroFeltDetail.png'
out.write_bytes(png)
print('FINAL_FELT_TEXTURE', out, size)
