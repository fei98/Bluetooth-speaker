"""Compile the user-approved cat poses into row-compressed RGB565."""
import sys
from pathlib import Path
from io import BytesIO
from itertools import groupby
import resvg_py
from PIL import Image

root=Path(__file__).resolve().parents[1]
out=root/'local'
sys.path.insert(0,str(root))
from art.dance import STEPS,scene,BG

def pixels(svg):
    png=resvg_py.svg_to_bytes(svg_string=svg)
    img=Image.open(BytesIO(png))
    return [(r>>3)<<11|(g>>2)<<5|(b>>3) for r,g,b,a in img.get_flattened_data()]

def poses():
    blank=0x20c6
    for power in range(3):
        for step in range(STEPS):
            data=pixels(scene(step,power))
            assert len(data)==220*184
            assert all(v==blank for i,v in enumerate(data) if i%220 in (0,219) or i//220 in (0,183)),(power,step)
            yield data


def stage():
    data=pixels((root/'art/singer.svg').read_text(encoding='utf8'))
    assert len(data)==480*184
    assert all(data[y*480+x]==0x20c6 for x in range(130,350) for y in range(184))
    return data

def encode(data,width=220):
    packed=bytearray()
    for y in range(184):
        row=data[y*width:(y+1)*width]
        for value,items in groupby(row):
            n=len(list(items))
            while n:
                count=min(255,n)
                packed.extend((count,value>>8,value&255))
                n-=count
    assert [h*256+l for n,h,l in zip(packed[::3],packed[1::3],packed[2::3])
            for _ in range(n)]==data
    return bytes(packed)

def build():
    out.mkdir(exist_ok=True)
    dest=out/'dance.h'
    raw=bytearray(encode(stage(),480))
    unique={}
    indices=[]
    for data in poses():
        packed=encode(data)
        if packed not in unique:
            unique[packed]=len(raw)
            raw.extend(packed)
        indices.append(unique[packed])
    with dest.with_suffix('.tmp').open('w',encoding='ascii') as f:
        f.write('static const uint32_t poseOffsets[]={'+','.join(map(str,indices))+'};\n')
        f.write('static const char graphics[]=\n')
        for i in range(0,len(raw),128):
            f.write('"'+''.join(f'\\x{x:02x}' for x in raw[i:i+128])+'"\n')
        f.write(';\n')
    dest.with_suffix('.tmp').replace(dest)
    print('Animation verified:',len(indices),'poses,',len(unique),'unique,',len(raw),'bytes')

if __name__=='__main__':
    build()
