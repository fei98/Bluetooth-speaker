"""Render a silent, panel-size preview from the production poses and font."""
from math import sin
import re
import zlib
from PIL import Image
from make_art import STEPS,poses,stage,out,encode

def decode565(v):
    r,g,b=v>>11,v>>5&63,v&31
    return (r<<3|r>>2,g<<2|g>>4,b<<3|b>>2)

def subtitle(base):
    raw=(out/'glyphs.h').read_text('ascii')
    codes=[int(i) for i in re.findall(r'\d+',raw.split('codes[]={')[1].split('};')[0])]
    offsets=list(map(int,raw.split('blockOffsets[]={')[1].split('}')[0].split(',')))
    packed=bytes.fromhex(''.join(re.findall(r'\\x([0-9a-f]{2})',raw)))
    glyphs=b''.join(zlib.decompress(packed[a:b],-15) for a,b in zip(offsets,offsets[1:]))
    def text(top,s,size,ink):
        x0=(480-len(s)*size)//2
        for i,ch in enumerate(s):
            start=codes.index(ord(ch))*128
            data=glyphs[start:start+128]
            for y in range(size):
                for x in range(size):
                    xx=x*32//size
                    if data[y*32//size*4+xx//8]&(128>>(xx%8)):
                        base[(top+y)*480+x0+size*i+x]=ink
    text(209,'今天也要准点下班',32,0xff32)
    text(277,'月薪喵',24,0x7f3a)

def render():
    base=stage()+[0x20c6]*480*136
    subtitle(base)
    frames=list(poses())
    sizes=[len(encode(sprite)) for sprite in frames]
    print('Frames, largest, total:',len(sizes),max(sizes),sum(sizes))
    colors={c:decode565(c) for f in frames+[base,[0x76f9,0xfdb0,0xfbb2]] for c in f}
    animation=[]
    bars=[1]*10
    for i in range(3*STEPS):
        level=[2,1,2][i//STEPS]
        power=(6,6,8,10,10,9,7,5)[i%8]-(2-level)*2
        frame=base[:]
        sprite=frames[level*STEPS+i%STEPS]
        for y in range(184):
            pos=480*y+130
            frame[pos:pos+220]=sprite[220*y:220*y+220]
        for k in range(10):
            n=1+power*(6+int(4*sin(k*1.44+i*.9)))//10
            bars[k]=max(n,bars[k]-2)
            for j in range(bars[k]):
                ink=0x76f9 if j<5 else 0xfdb0 if j<8 else 0xfbb2
                for x in (20+10*k,453-10*k):
                    for y in range(152-j*6,156-j*6):
                        frame[y*480+x:y*480+x+7]=[ink]*7
        img=Image.new('RGB',(480,320))
        img.putdata([colors[c] for c in frame])
        animation.append(img)
    animation[0].save(out/'dance_v2.gif',save_all=True,append_images=animation[1:],loop=0,duration=100,optimize=False,disposal=1)
    for i in (3,8,13):
        animation[i].save(out/f'step{i}.png')

if __name__=='__main__':
    render()
