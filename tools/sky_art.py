"""Paint original pixel scenery and compile the LCD atlas for Skyrail Dash."""
from math import sin, cos, pi, sqrt
from pathlib import Path
from random import Random
import os
from PIL import ImageFont
import runner_art
import track_art

rng = Random(5806)
rnd, pick = rng.randint, rng.choice
NIGHT, INK, TEAL, MINT, CREAM = 0x17223e, 0x283352, 0x197688, 0x75ffe4, 0xfff5ca


def blend(a,b,k):
    return sum(round(((a>>i)&255)*(1-k)+((b>>i)&255)*k)<<i for i in (0,8,16))


class Raster:
    def __init__(self,w,h,c=-1):
        self.w,self.h=w,h
        self.p=[[c]*w for _ in range(h)]

    def box(self,x,y,w,h,c):
        a,b=max(0,x),min(x+w,self.w)
        if b>a:
            for j in range(max(0,y),min(y+h,self.h)):
                self.p[j][a:b]=[c]*(b-a)

    def oval(self,x,y,a,b,c):
        for j in range(-b,b+1):
            w=round(a*sqrt(1-(j/(b+0.35))**2))
            self.box(x-w,y+j,w*2+1,1,c)

    def line(self,x,y,xx,yy,c,w=1):
        n=max(1,abs(xx-x),abs(yy-y))
        for i in range(n+1):
            self.box(round(x+(xx-x)*i/n),round(y+(yy-y)*i/n),w,w,c)

    def border(self,c):
        pts=[(x,y) for y,row in enumerate(self.p) for x,v in enumerate(row) if v>=0]
        for x,y in pts:
            for i,j in ((x-1,y),(x+1,y),(x,y-1),(x,y+1)):
                if 0<=i<self.w and 0<=j<self.h and self.p[j][i]==-1:
                    self.p[j][i]=c


def sky():
    c=Raster(280,320)
    box,oval,line=c.box,c.oval,c.line
    gradient=[(0,0x357da7),(25,0x5acacc),(53,0xffde99),(87,0xff9b78),(118,0xffdb9b),
              (143,0xb9b0c0),(197,0x6c90b6),(255,0x497498),(319,0x224269)]
    for (y0,a),(y1,b) in zip(gradient,gradient[1:]):
        for y in range(y0,y1+1):
            box(0,y,280,1,blend(a,b,(y-y0)/(y1-y0)))
    for r,col in [(32,0xfade95),(28,0xffe898),(23,0xfff7c6),(20,0xfffbdc)]:
        oval(161,66,r,r,col)
    for _ in range(40):
        x,y=rnd(-5,271),rnd(12,76)
        l=rnd(5,36)
        box(x,y,l,1,blend(c.p[y][max(x,0)],0xfff3c0,0.52))
        if x<107 or x>180:
            box(x+3,y-2,l//3,2,blend(c.p[y][max(x,0)],0xfff4bd,0.45))

    def cloud(x,y,size,cols):
        for dx,dy,w in [(-7,0,6),(-3,-3,6),(1,-3,8),(6,-1,5),(8,1,4),(0,1,9)]:
            a=round(w*size/10)
            b=max(1,round(w*size/16))
            xx=x+round(dx*size/10)
            yy=y+round(dy*size/10)
            oval(xx,yy,a,b,cols[0])
            oval(xx,yy-2,a,b,cols[1])
            oval(xx-1,yy-3,a-1,max(1,b-1),cols[2])
        box(x-size-5,y+2,2*size+11,2,cols[1])
        box(x-size*2,y+3,size-4,1,cols[2])

    pastel=(0xe38983,0xffbe8b,0xffefbd)
    for x,y,s in [(22,40,20),(59,46,16),(230,33,19),(209,42,8),(269,26,18),
                  (107,57,8),(200,60,9),(8,55,19)]:
        cloud(x,y,s,pastel)

    # Tapered ridges catching the evening light.
    for layer,pal in enumerate([(0xc57f8c,0xf0a188,0xffc18a),(0x795f89,0xa5708c,0xe2917c),
                                (0x33587c,0x59668c,0xb97a89)]):
        for x in range(0,305,13+layer*7):
            h=rnd(14,38)+layer*5
            top=96+layer*16-h
            if layer==0 and 135<x<180: top+=19
            side=1 if x<153 else -1
            for i in range(0,96):
                half=1+int((i+1)**0.74*(0.65+layer*0.27))
                half+=int(2*sin(i*.26+x)+1.6*cos(i*.48))
                half=max(1,half)
                box(x-half,top+i,2*half+1,1,pal[0])
                box(x-half//2 if side>0 else x-half,top+i,half+half//2,1,pal[1])
                box(x+half-2 if side>0 else x-half,top+i,3,1,pal[2])
    for x in range(-4,303,18):
        cloud(x,rnd(95,108),rnd(9,16),pastel)
    for j in range(6):
        p=(0x7386b6,0xc19cb4,0xffcca0) if j<2 else (0x435584,0x687fac,0x9f9fc3)
        for x in range(-10,310,31):
            cloud(x+rnd(-10,10),133+31*j+rnd(-8,6),rnd(14,35),p)

    def pine(x,y,s):
        line(x,y-s,x,y,0x382e49,2)
        for i in range(s*3//4):
            a=1+int((i+1)*.3)+(i%4)//2
            box(x-a,y-s+i,a*2,1,0x185363)
            box(x,y-s+i,a,1,0x228378 if i%5<3 else 0x24546b)
        box(x,y-s-1,2,3,0xd6d55c)

    def sakura(x,y,r):
        line(x,y,x-3,y-r,0x41263e,3)
        line(x,y-2,x+r,y-r,0x41263e)
        for i in range(14):
            u=x+rnd(-r,r)
            v=y-r-rnd(0,r)
            oval(u,v,r//2+1,r//3+2,0x8d355b)
            oval(u,v-2,r//2+1,r//3+2,0xdf5465)
            oval(u+1,v-3,r//2,r//3,0xff947e)
            box(u+1,v-5,3,1,0xffda9a)

    def pagoda(x,y,n):
        for level in range(n):
            w=13-2*level
            box(x-w+3,y-10,2*w-5,11,INK)
            for j in range(x-w+5,x+w-3,4):
                box(j,y-8,2,8,0xb8433e)
                box(j+1,y-7,1,5,0xffc458)
            for side in (-1,1):
                u=x+(w+1)*side
                box(u,y-9,1,4,NIGHT)
                box(u-1,y-7,3,4,0xe55831)
                box(u,y-6,1,2,0xffed60)
            for dx in range(-w-4,w+5):
                drop=round(5*min(abs(dx)/w,1)-max(0,abs(dx)-w)*.7)
                box(x+dx,y-16+drop,1,5,0x202942)
                box(x+dx,y-16+drop,1,2,0x21777d)
                box(x+dx,y-16+drop,1,1,0x82d8ae)
                box(x+dx,y-11+drop,1,1,0xe19248)
            y-=14
        line(x,y-1,x,y-10,INK)
        oval(x,y-8,1,1,0xffd13d)
        box(x+1,y-9,7,2,0xd44649)
        box(x+5,y-8,6,2,0xde4a43)

    def island(x,y,w,levels):
        # Cut stone facets, trailing vines and thin waterfalls.
        for u in range(-w,w+1):
            h=round((w-abs(u))*.99)+rnd(1,5)
            box(x+u,y,1,h,0x293852)
        for u in range(-w+2,w-2,4):
            h=round((w-abs(u))*.88)+rnd(0,6)
            co=pick([0x444369,0x344c69,0x505173,0x3d385e])
            box(x+u,y+2,4,h,co)
            box(x+u+2,y+3,2,h//2,0x7c6c84)
        for u in range(-w+4,w-2,5):
            box(x+u,y-3,4,rnd(7,16),0x257070)
            box(x+u+1,y-2,1,rnd(3,13),0x7cb353)
            oval(x+u,y-2,5,3,0x30985b)
            oval(x+u,y-4,4,2,0xb3d757)
        u=x+(w//2 if x<130 else -w//2)
        for i,color in enumerate([0x1c6383,0x39abc0,0x9deedf,0xe3ffd7,0x6de4ce,0x36c8c7,0x269ab1]):
            box(u+i,y-3,1,54+rnd(0,6),color)
            box(u+i,y+10+rnd(0,19),1,rnd(4,14),0xa3e9db)
        for j in range(7):
            pine(x+pick([-1,1])*rnd(8,w-3),y-4,rnd(9,18))
        if levels: pagoda(x,y-5,levels)
        sakura(x+(-w+9 if x<135 else w-9),y-5,9)
        cloud(u+2,y+53,17,(0x61588a,0xb698ae,0xf3b49d))

    island(63,86,32,3)
    island(221,95,31,2)
    island(14,142,29,1)
    island(276,146,31,1)
    for x in (17,50,97,201,246,269):
        cloud(x,158+rnd(-5,6),14,(0x83658e,0xe09a94,0xffcf9b))
    for side in (-1,1):
        x=140+side*125
        island(x,232,44,1)
        for i in range(8):
            sakura(x+rnd(-20,20),270+i*10,16)
    for x,y in [(109,40),(117,45),(131,36),(192,61)]:
        line(x-3,y-1,x,y+1,0x66445d)
        line(x,y+1,x+3,y-1,0x66445d)
    return c.p


def path_tiles():
    c=Raster(216,128,0x664655)
    box=c.box
    for lane in range(3):
        x=9+lane*66
        for j in range(4):
            y=j*32
            col=pick([0xeeac6a,0xec9d59,0xffba70,0xf2a563])
            box(x,y,66,32,0x854558)
            box(x+1,y,64,31,0xb55d49)
            box(x+1,y,64,28,col)
            box(x+2,y,62,2,0xffdb8c)
            box(x+3,y+3,60,2,blend(col,0xffdc82,.36))
            box(x+2,y+26,62,3,blend(col,0xb05249,.3))
            for k in range(22):
                dx=rnd(4,54)
                box(x+dx,y+rnd(6,25),rnd(1,7),rnd(1,2),blend(col,pick([0xffefad,0xb65d4a]),.28))
            if rnd(0,2)==1:
                u=x+rnd(10,53)
                for i in range(7):
                    box(u-2+i//3,y+i,2,1,0xca714b)
                    box(u+i//3,y+i,1,1,0xffcf84)
        if lane:
            box(x-2,0,5,128,0xb65e4b)
            box(x-1,0,3,128,0xffe49a)
            for j in range(0,128,32):
                box(x-1,j+19,3,11,0xce754e)
    for side in (0,1):
        u=side*207
        for k,col in enumerate([INK,0x137585,0x4abcaa,0x93f7cd,0x1a8a8c,0x136079,0x233752,0xffc45a,0xf28232]):
            box(u+(8-k if side else k),0,1,128,col)
        for y in range(0,128,32):
            box(u,y,9,3,INK)
            box(u,y,9,1,0xffc257)
            for d in range(-3,4):
                a=3-abs(d)
                box(u+4-a,y+15+d,2*a+1,1,0xffd449)
                if a>1: box(u+5-a,y+15+d,2*a-1,1,0xfff6b6)
    return c.p


def lettering(english=False):
    """Rasterize complete labels from installed Source Han Sans CN. No live glyph lookup."""
    root=Path(os.getenv('DASH_FONT_DIR',str(Path.home()/'Library/Fonts')))
    out={}
    def raster(s,size,heavy=False):
        key='Heavy' if heavy else 'Medium'
        f=ImageFont.truetype(str(root/('SourceHanSansCN-'+key+'.otf')),size)
        empty=bytes(f.getmask(chr(0x10ffff)))
        for ch in s:
            if not ch.isspace():
                assert bytes(f.getmask(ch))!=empty and f.getmask(ch).getbbox(), ch
        m=f.getmask(s,mode='L')
        w,h=m.size
        assert english or w<224
        return [list(bytes(m)[y*w:y*w+w]) for y in range(h)]
    def label(name,s,size=14,color=CREAM):
        bitmap=raster(s,size)
        result=[]
        for row in bitmap:
            result.append([-1 if a<68 else color if a>=150 else blend(INK,color,.60) for a in row])
        out[name]=result
    def logo(s):
        if not english:
            mask=raster(s,39,True)
        else:
            # Condense the tall capitals into the original title slot.
            # Average each horizontal span before adding the gold bevel.
            glyphs=[raster(ch,44,True) if ch!=' ' else [] for ch in s]
            height=max(map(len,glyphs))
            mask=[[] for _ in range(height)]
            for glyph in glyphs:
                if not glyph:
                    for row in mask: row.extend([0]*6)
                    continue
                ink=[x for x in range(len(glyph[0])) if any(row[x] for row in glyph)]
                w=round(len(ink)/2.15)
                edges=[ink[0]+round(x*len(ink)/w) for x in range(w+1)]
                for y,row in enumerate(mask):
                    iy=y-(height-len(glyph))//2
                    src=glyph[iy] if 0<=iy<len(glyph) else [0]*len(glyph[0])
                    row.extend(round(sum(src[a:b])/(b-a)) for a,b in zip(edges,edges[1:]))
                    row.extend([0,0])
            assert len(mask[0])<=159 and height<=38
        h,w=len(mask),len(mask[0])
        r=Raster(w+(19 if english else 31),h+17)
        def fill(dx,dy,kind):
            for y,row in enumerate(mask):
                for x,a in enumerate(row):
                    if a<96: continue
                    u=x+(0 if english else 3*(x//39))+6+(h-y)//6+dx
                    v=y+5+dy-round(sin(x*pi/w)*3)
                    col=[0x23243f,0x713042,0xcd4932,0xffd144][kind]
                    if kind==3:
                        col=blend(0xfffcce,0xffde4d,min(1,y*2/h)) if y<h*.52 else blend(0xffc52b,0xff7923,(y/h-.52)*2)
                    r.box(u,v,1,1,col)
        for i in range(2,7): fill(0,i,0)
        fill(0,0,0)
        for _ in range(3): r.border(NIGHT)
        fill(0,4,1)
        fill(0,2,2)
        fill(0,1,1)
        fill(0,0,3)
        return r.p
    if english:
        # Constrain glyph masks to safe label boxes, including padding from
        # nearby icons, numbers and button chevrons. No runtime text scaling.
        def text(name, s, size, width, height, color=CREAM, bold=False, bottom=False):
            mask=raster(s,size,bold)
            w,h=len(mask[0]),len(mask)
            assert w<=width and h<=height, (name,s,w,h,width,height)
            top=(height-h) if bottom else (height-h)//2
            r=Raster(w,height)
            for y,row in enumerate(mask):
                r.p[y+top]=[-1 if a<56 else color if a>=151 else blend(INK,color,.65) for a in row]
            out[name]=r.p

        out['logo']=logo('SKYRAIL DASH')
        text('tag','E N D L E S S   R U N',10,104,8,0xffe991)
        text('hold','Hold',10,24,14,MINT,True)
        text('tilt','Tilt',14,56,15,MINT,True)
        text('key','Buttons',14,56,15,MINT,True)
        text('switch','↑↓ Switch',11,60,12,0xb7d2dc)
        text('keyhelp','↑ Left    ↓ Right    OK Dodge',13,184,15)
        text('tilthelp','Tilt to steer  ↑ Jump  ↓ Slide',13,180,15)
        text('go','OK  Start',13,76,16,NIGHT,True)
        text('retry','OK  Retry',13,76,16,NIGHT,True)
        text('resume','OK  Resume',12,76,16,NIGHT,True)
        text('neutral','Hold still',13,57,16,0xffda82)
        text('centered','Ready!',14,57,16,MINT,True)
        text('lost','Tilt off · Use buttons',12,126,15,0xffbc83)
        text('ready','Get ready',14,74,16)
        for name,s in [('jump','↑ Jump'),('duck','↓ Slide'),('keyjump','OK Jump'),
                       ('keyduck','OK Slide'),('left','Tilt left'),('right','Tilt right'),
                       ('keyleft','↑ Left'),('keyright','↓ Right')]:
            text(name,s,14,72,16)
        text('paused','Paused',22,164,24,MINT,True)
        text('end','Run complete',20,164,24,0xffdb55,True)
        text('record','New best!',21,164,24,0xffd459,True)
        text('best','Best',14,32,15,0xffecb3,True)
        text('meter','m',12,12,13,0xffedb0,True,True)
        text('needjump','Jump over red hurdles',13,166,16,0xffae74)
        text('needslide','Slide under teal gates',13,166,16,MINT)
        text('needlane','Switch lanes at statues',13,166,16,0xffbd9b)
        text('pausekey','Hold OK to pause',12,108,14,MINT)
        text('pausetilt','OK to pause',12,81,14,MINT)
        text('steertilt','Tilt to change lanes',12,152,15,MINT)
        text('steerkey','Use ↑ and ↓ to steer',12,152,15,MINT)
        return out

    out['logo']=logo('云桥疾跑')
    label('tag','S K Y R A I L   D A S H',10,0xffe991)
    label('tilt','体感模式',14,MINT)
    label('key','按键模式',14,MINT)
    label('switch','上下切换',11,0xa2bcc9)
    label('keyhelp','上左移  下右移  确定闪避',13)
    label('tilthelp','倾斜换道  上跳跃  下滑铲',13)
    label('go','确定开跑',16,NIGHT)
    label('retry','确定再跑',16,NIGHT)
    label('resume','确定继续',16,NIGHT)
    label('neutral','拿稳校准',14,0xffda82)
    label('centered','校准完成',14,MINT)
    label('lost','体感中断，按键继续',14,0xffbc83)
    label('ready','准备出发',14)
    label('jump','上键跳跃',15)
    label('duck','下键滑铲',15)
    label('keyjump','确定跳跃',15)
    label('keyduck','确定滑铲',15)
    label('left','向左倾斜',14)
    label('right','向右倾斜',14)
    label('keyleft','上键左移',14)
    label('keyright','下键右移',14)
    label('paused','休息一下',23,MINT)
    label('end','本次旅程',21,0xffdb55)
    label('record','新纪录！',21,0xffd459)
    label('best','最远',14,0xffecb3)
    label('meter','米',13,0xffedb0)
    label('needjump','红色矮栏要跳过',13,0xffae74)
    label('needslide','青色横梁要滑过',13,MINT)
    label('needlane','换道避开石像',13,0xffbd9b)
    label('pausekey','长按确定暂停',12,MINT)
    label('pausetilt','按确定暂停',12,MINT)
    return out


def extra():
    out={}
    r=Raster(15,13)
    r.box(0,6,15,2,0xffbc38)
    for x in (0,13): r.box(x,4,2,6,0xffbc38)
    r.oval(7,6,3,3,NIGHT)
    r.oval(7,6,2,2,0xffda82)
    out['level']=r.p
    r=Raster(15,13)
    r.line(0,5,4,9,MINT,3)
    r.line(4,9,12,1,MINT,3)
    out['checked']=r.p
    for n in (0,1):
        r=Raster(11,11)
        for j in range(-5,6):
            w=0 if abs(j)>=3 else 1 if j else 5
            r.box(5-w,5+j,1+2*w,1,0xfff7ba if not n else MINT)
        r.oval(5,5,1,1,0xffffff)
        out['spark%d'%n]=r.p
    return out


def export(atlas,english=False):
    def word(c):
        if c<0: return 0
        s=((c>>8)&0xf800)|((c>>5)&0x7e0)|((c>>3)&31)
        return ((s&255)<<8 | s>>8) or 1
    path='main/sky_labels_en.inc' if english else 'main/sky_art.inc'
    with open(path,'w') as f:
        print('// Generated by tools/sky_art.py. Zero is transparent. Big-endian RGB565 on LCD.',file=f)
        for name,pixels in atlas.items():
            if english:
                name='en_'+name
            assert all(len(row)==len(pixels[0]) for row in pixels)
            print('static const uint16_t data_%s[]={'%name,file=f)
            for row in pixels:
                print(','.join('0x%04x'%word(p) for p in row)+',',file=f)
            print('};',file=f)
            if name not in ('sky','road'):
                print('static const image_t a_%s={%d,%d,data_%s};'%(name,len(pixels[0]),len(pixels),name),file=f)
        if not english:
            print('static const int16_t wave[256]={'+','.join(str(round(256*sin(2*pi*i/256))) for i in range(256))+'};',file=f)
            print('static const int32_t depth[222]={'+','.join(str(round(188*7000/(y-72)-7000)) for y in range(98,320))+'};',file=f)
    print(len(atlas),'assets, bytes:',sum(len(p)*len(p[0])*2 for p in atlas.values()))


if __name__=='__main__':
    import argparse
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--en',action='store_true',help='Generate only the English labels')
    if parser.parse_args().en:
        export(lettering(english=True),english=True)
    else:
        export(dict(sky=sky(), road=path_tiles(), **runner_art.sprites(), **track_art.sprites(),
                    **lettering(), **extra()))
