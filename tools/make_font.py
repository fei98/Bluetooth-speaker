"""Build a fixed-width Noto Sans SC bitmap table in local/ for the ESP32."""
import os
import zlib
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
from fontTools.ttLib import TTFont

root=Path(__file__).resolve().parents[1]
path=Path(os.environ.get('PIXEL_SHOP_FONT','C:/Windows/Fonts/NotoSansSC-VF.ttf'))
available=TTFont(path).getBestCmap()
def include(c):
    if 32 <= c <= 255 or 0x2000 <= c < 0x2070 or 0x3000<= c <=0x30ff or 0xff01<=c<=0xff60:
        return True
    if 0x4e00<=c<=0x9fff:
        high=chr(c).encode('big5','ignore')[:1]
        return bool(chr(c).encode('gb2312','ignore') or b'\xa4'<=high<=b'\xc6')
    return chr(c) in '♪♫♥♡★☆…□'

codes=sorted(c for c in available if include(c))
font=ImageFont.truetype(str(path),31)
font.set_variation_by_axes([580])
canvas=Image.new('L',(32,32))
draw=ImageDraw.Draw(canvas)
def bitmap(c):
    canvas.paste(0,(0,0,32,32))
    ch=chr(c)
    left,top,right,bottom=font.getbbox(ch,anchor='ls')
    center=8 if c<128 else 16
    baseline=26 if c<256 else min(32-bottom,max(-top,27))
    draw.text((center-(right+left)//2,baseline),ch,font=font,fill=255,anchor='ls')
    return canvas.point([0]*106+[255]*150,mode='1').tobytes()

out=root/'local'/'glyphs.h'
out.parent.mkdir(exist_ok=True)
with out.with_suffix('.tmp').open('w',encoding='ascii') as f:
    f.write('// Noto Sans SC bitmap subset. See fonts/OFL.txt.\n')
    f.write('static const uint16_t codes[]={\n')
    for i in range(0,len(codes),16):
        f.write(','.join(str(c) for c in codes[i:i+16])+',\n')
    packed=bytearray()
    offsets=[0]
    for start in range(0,len(codes),8):
        raw=b''.join(bitmap(c) for c in codes[start:start+8])
        block=zlib.compress(raw,9)[2:-4]
        assert zlib.decompress(block,-15)==raw
        packed.extend(block)
        offsets.append(len(packed))
    f.write('};\nstatic const uint32_t blockOffsets[]={'+','.join(map(str,offsets))+'};\n')
    f.write('static const char compressedFont[]=\n')
    for start in range(0,len(packed),128):
        f.write('"'+''.join(f'\\x{v:02x}' for v in packed[start:start+128])+'"\n')
    f.write(';\n')
out.with_suffix('.tmp').replace(out)
print('Glyph count:',len(codes),'Flash bytes:',len(packed)+len(codes)*2+len(offsets)*4)
