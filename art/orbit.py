"""Generate the starfield, gas giant, occlusion mask and numeral coverage maps."""
import math as m, random
from functools import lru_cache
import numpy as np
from PIL import Image, ImageDraw as D,ImageFilter as F,ImageFont,ImageChops as C
W,H=480,320
Y,X=np.mgrid[0:H,0:W].astype('f')
rng=random.Random
tau=m.tau
def rgb(c):
    if not isinstance(c,str):return c
    return tuple(bytes.fromhex(c))
def img(a):
    return Image.fromarray(np.clip(a,0,255).astype('uint8'))
def gradient(stops):
    yy,c=zip(*stops)
    cols=np.array([rgb(k) for k in c])
    return np.stack([np.interp(Y,yy,cs) for cs in cols.T],axis=2).astype('f')
def glow(ar,x,y,w,h,color,pow=1):
    ar+=np.exp(-(((X-x)/w)**2+((Y-y)/h)**2)*pow)[:,:,None]*np.array(rgb(color))
def rect(d,x,y,w,h,col):
    if w>=1 and h>=1:d.rectangle((int(x),int(y),int(x+w-1),int(y+h-1)),fill=rgb(col))
def circle(d,x,y,r,col):
    d.ellipse((x-r,y-r,x+r,y+r),fill=rgb(col))
def stars(im,n,end,seed=111):
    d=D.Draw(im);r=rng(seed)
    for i in range(n):
        x,y=r.randrange(W),r.randrange(end)
        col=r.choice(['5862a5','aeadd6','7d80b7','96aff3','45477e','54679a'])
        if i%20==0:
            rect(d,x-2,y,5,1,col);rect(d,x,y-2,1,5,col);col='f8f9ff'
        rect(d,x,y,1,1,col)
# Continuous chamfered display numerals in a 14 by 20 design grid.
def numeral(d,x,y,k,ch,slant):
    def shape(pts,fill=255):
        d.polygon([(round(x+k*(a+slant*(20-b))),round(y+k*b)) for a,b in pts],fill=fill)
    def box(a,b,w,h,r=0,fill=255):
        shape([(a+r,b),(a+w-r,b),(a+w,b+r),(a+w,b+h-r),(a+w-r,b+h),(a+r,b+h),(a,b+h-r),(a,b+r)],fill)
    if ch==':':
        box(0,5,3,3,.55);box(0,13,3,3,.55);return
    if ch=='1':
        shape([(2,3),(7,0),(10,0),(10,17),(13,17),(13,20),(2,20),(2,17),(6,17),(6,4),(2,6)]);return
    if ch=='7':
        shape([(0,0),(14,0),(14,4),(7,20),(2.8,20),(10.2,3.5),(0,3.5)]);return
    if ch=='4':
        shape([(0,11),(6,0),(10,0),(4,11.5),(9,11.5),(9,6.5),(13,6.5),(13,11.5),(14.5,11.5),(14.5,15),(13,15),(13,20),(9,20),(9,15),(0,15)]);return
    if ch in '0689':
        box(0,0,14,20,2.5);box(3.8,3.4,6.4,13.2,1.1,0)
        if ch=='0':return
        if ch=='6':box(9,3.4,6,4.8,0,0)
        if ch=='9':box(-1,11.8,6,4.8,0,0)
        box(2.7,8.2,8.6,3.6);return
    if ch in '25':
        pts=[(0,0),(11.7,0),(14,2.3),(14,9.4),(11.7,11.7),(4.5,11.7),(3.8,12.4),(3.8,16.6),(14,16.6),(14,20),(0,20),(0,10.6),(2.3,8.3),(9.5,8.3),(10.2,7.6),(10.2,4.1),(9.5,3.4),(0,3.4)]
        shape(pts if ch=='2' else [(14-a,b) for a,b in pts]);return
    if ch=='3':
        shape([(0,0),(11.6,0),(14,2.4),(14,8.3),(12.3,10),(14,11.7),(14,17.6),(11.6,20),(0,20),(0,16.6),(9.4,16.6),(10.2,15.8),(10.2,12.5),(9.4,11.7),(2,11.7),(2,8.3),(9.4,8.3),(10.2,7.5),(10.2,4.2),(9.4,3.4),(0,3.4)])
@lru_cache(None)
def space():
    ar=gradient([(0,'030620'),(125,'090c2e'),(230,'291150'),(320,'080a24')])
    glow(ar,57,220,120,50,'3f1754');glow(ar,414,172,97,60,'094373')
    theta=np.arctan2(Y-210,X-236);rho=np.hypot(X-236,Y-210)
    n=np.random.default_rng(5)
    for freq in [12,24,48,96]:
        v=n.random((freq,freq))
        swirl=np.sin(X/freq+np.cos(Y/freq))*.12
        ar+=np.exp(-((Y-230+(X-245)*.23)/70)**2)[:,:,None]*(np.asarray(Image.fromarray(v.astype("f")).resize((W,H)))+swirl-.4)[:,:,None]*np.array([10,8,18])
    im=img(ar);stars(im,500,320,13)
    return im
@lru_cache(None)
def planet():
    # A tilted gas giant with a fine, partially transparent ring system.
    u=X-248;v=Y-249
    a=-.253
    xx=(u*m.cos(a)+v*m.sin(a))
    yy=(-u*m.sin(a)+v*m.cos(a))
    rr=np.hypot(xx,yy/.205)
    R=90
    dist=np.hypot(xx,yy)/R
    z=np.sqrt(np.maximum(0,1-dist**2))
    light=np.clip(-.65*xx/R-.79*yy/R+.09*z,0,1)
    bands=yy-8*z+np.cos(xx*.04+yy*.018)*1.17+np.sin(yy*.865)*.65
    f=.45+.11*np.cos(bands*.22)+.06*np.cos(bands*.53)+.07*np.cos(bands*.83)+.11*np.sin(bands*.113)+.1*np.sin(bands*.065)
    col=np.array([17,9,53])+light[:,:,None]**.96*(np.array([20,55,94])+f[:,:,None]*np.array([91,183,193]))
    col+=((1-z)**3*light)[:,:,None]*np.array([116,218,198])
    col+=((1-z)**2*(1-light))[:,:,None]*np.array([86,30,105])
    col*=(1-.5*np.clip((-xx-12)/53,0,1)*np.exp(-((yy-10-z*9)/7)**4))[:,:,None]
    stripe=np.clip(.66+.17*np.sin(rr*1.73)+.12*np.cos(rr*.65)+.16*np.cos(rr*.25),.15,1)
    ring=(rr>106)&(rr<178)&((rr<141)|(rr>147))&((rr<167)|(rr>169)) | ((rr>185)&(rr<188)) | ((rr>98)&(rr<101))
    ringcol= (np.array([225,104,170])+(np.clip((rr-105)/80,0,1))[:,:,None]*np.array([-143,67,88]))*stripe[:,:,None]
    ringcol+=np.where((rr>136)&(rr<141)|(rr>149)&(rr<152),85,0)[:,:,None]
    ringcol*=(1-.63*((xx>0)&(yy<4)&(xx<121)))[:,:,None]
    body=dist<=1
    front=ring&((yy>0)|~body)
    obj=np.where(front[:,:,None],ringcol,col)
    mask=Image.fromarray(np.where(body|front,255,0).astype('uint8'))
    obj=img(obj)
    ink=Image.new('RGB',(W,H));ink.paste(obj,(0,0),mask)
    aura=ink.filter(F.GaussianBlur(7)).point(lambda x:x*.5)
    return mask,obj,aura
@lru_cache(None)
def warpstars():
    r=rng(8)
    return [(r.random()*tau,r.random(),r.uniform(1.2,4.7),r.choice(['69e9ff','eee7ff','c365ff','4687ec','ff81d4'])) for _ in range(175)]

def glyph(ch,small=False):
    width,height,size=(42,72,2.32) if small else (68,112,4.15)
    y=height-15-20*size
    atlas=Image.new('L',(width*3,height*3))
    d=D.Draw(atlas)
    x=(width-size*(3 if ch==':' else 14))*.5
    if ch=='-':
        d.rectangle((x*3,(y+9*size)*3,(x+14*size)*3,(y+12*size)*3),fill=255)
    else:
        numeral(d,x*3,y*3,size*3,ch,0)
    a=atlas.resize((width,height),Image.Resampling.LANCZOS)
    core=np.asarray(a)
    shadow=np.asarray(C.offset(a.filter(F.MaxFilter(5)),0,3))
    light=np.asarray(a.filter(F.GaussianBlur(5)))
    # A single byte selects glow, shaded contour or solid glyph coverage.
    col=np.where(core>10,128+core//2,np.where(shadow>72,64+shadow//4,light//4))
    if ch==':':
        col=col[:,22:46]
    return col.astype('uint8').tobytes()

def put(f,name,data):
    f.write(f'alignas(4) static const char {name}[]=\n')
    for i in range(0,len(data),128):
        f.write('"'+''.join(f'\\x{z:02x}' for z in data[i:i+128])+'"\n')
    f.write(';\n')

def build():
    from pathlib import Path
    out=Path(__file__).resolve().parents[1]/'local'/'orbit.h'
    out.parent.mkdir(exist_ok=True)
    im=space().copy()
    mask,obj,aura=planet()
    im=C.add(im,aura)
    im.paste(obj,(0,0),mask)
    d=D.Draw(im)
    for i,j,radius,color in [(0,0,15,'78429e'),(-1,-1,15,'deb4fa'),(3,2,14,'483074'),(5,3,12,'27174f')]:
        circle(d,78+i,168+j,radius,color)
    circle(D.Draw(mask),78,168,17,255)
    v=np.asarray(im).astype('uint16')
    sky=(((v[:,:,0]>>3)<<11)|((v[:,:,1]>>2)<<5)|(v[:,:,2]>>3)).astype('<u2')
    block=np.packbits(np.asarray(mask)>0)
    hint=Image.new('L',(144,24))
    pen=D.Draw(hint)
    font=ImageFont.load_default(size=17)
    pen.text((72,12),'S Y N C   T I M E',fill=255,anchor='mm',font=font)
    # Match the two status masks to the 16x8 partial-refresh tiles.
    bt=Image.new('L',(32,32))
    D.Draw(bt).line([(8,9),(22,22),(15,28),(15,4),(22,10),(8,23)],fill=255,width=3,joint='curve')
    wifi=Image.new('L',(32,32))
    pen=D.Draw(wifi)
    for r in (19,13,7):
        pen.arc((16-r,25-r,16+r,25+r),222,318,fill=255,width=3)
    pen.ellipse((14,23,18,27),fill=255)
    with out.with_suffix('.tmp').open('w',encoding='ascii') as f:
        put(f,'sky',sky.tobytes())
        put(f,'occlusion',block.tobytes())
        put(f,'hint',hint.tobytes())
        put(f,'btIcon',bt.tobytes())
        put(f,'wifiIcon',wifi.tobytes())
        put(f,'big',b''.join(glyph(c) for c in '0123456789-'))
        put(f,'small',b''.join(glyph(c,True) for c in '0123456789-'))
        put(f,'colon',glyph(':'))
        f.write('static const Ray rays[]={\n')
        for a,q,depth,c in warpstars():
            rr,gg,bb=rgb(c)
            f.write(f'{{{m.cos(a):.7f}f,{.78*m.sin(a):.7f}f,{q:.7f}f,{depth:.5f}f,{rr},{gg},{bb}}},\n')
        f.write('};\n')
    out.with_suffix('.tmp').replace(out)
    print('Generated orbital clock artwork')

if __name__=='__main__':
    build()
