"""Original marmalade sky courier. Each frame pivots at (32,62)."""
from math import isqrt

INK, DEEP, SLATE, LILAC = 0x201932, 0x36304A, 0x51516E, 0x83849E
BARK, RUSSET, TAN, HONEY, SUN = 0x542B32, 0x8E402D, 0xC56832, 0xF6A536, 0xFFDC61
FUR, COPPER, APRICOT, BUTTER = 0xFF8925, 0xDD5519, 0xFFB441, 0xFFE38A
PEACH, IVORY, LIGHT = 0xFFC28A, 0xFFF0C2, 0xFFFFEE
NAVY, BLUE, JADE, FOAM, ICE = 0x113452, 0x086281, 0x02ADAF, 0x51E5CD, 0xCEFFF2
PORT, DARK_RED, RED, CORAL = 0x691D39, 0xAC1731, 0xF12938, 0xFF6C48


class Canvas:
    def __init__(self):
        self.rows = [[-1] * 64 for _ in range(64)]

    def rect(self, x, y, w, h, color):
        assert 0 <= x < x+w <= 64 and 0 <= y < y+h <= 64, (x,y,w,h)
        for dy in range(y,y+h):
            self.rows[dy][x:x+w] = [color]*w

    def disk(self, x, y, r, color):
        for j in range(-r,r+1):
            q = isqrt(r*r+r-j*j)
            self.rect(x-q,y+j,2*q+1,1,color)

    def stroke(self, points, r, color):
        for (x,y),(u,v) in zip(points,points[1:]):
            n = max(1,abs(x-u),abs(y-v))
            for i in range(n+1):
                self.disk(x+((u-x)*i+n//2)//n, y+((v-y)*i+n//2)//n,r,color)

    def stamp(self,x,y,glyph,palette,mirror=False):
        for j,row in enumerate(glyph):
            for i,ch in enumerate(row):
                if ch != '.':
                    self.rect(x-i if mirror else x+i,y+j,1,1,palette[ch])


EAR = (
    '..###.........',
    '.#baa##.......',
    '.#bffaa##.....',
    '.#bfffaaa#....',
    '.#baabbbba#...',
    '.#ayyyyyraa#..',
    '.#aymmmyyraa#.',
    '.#aymmmmyrrra#',
    '.#aymommmorrra',
    '.#aymooooorrro',
    '.#aoooooooooro',
    '..#ooooooooooo',
    '..#ooooooooooo',
)
FUR_PALETTE = dict(zip('#abfrymo',(INK,BARK,RUSSET,TAN,COPPER,BUTTER,APRICOT,FUR)))
STRAP = (
    '....#######################....',
    '..##hhhhhhhhhhhhhhhhhhhhhhh##..',
    '##bbrrrbbbbbbrrrbbbbbbrrrbbbb##',
    'bbbaaaaaaa###########aaaaaaabbb',
    'aaaaaaaaaa#ywwwwwwhh#aaaaaaaaaa',
    '###########haaaahhhh###########',
    '..........#hhhhhhhhh#..........',
    '...........#########...........',
)
GOGGLE = (
    '..###..',
    '.#hhy#.',
    '#hbaby#',
    '#h#lfa#',
    '#y#ift#',
    '#r#ftt#',
    '#r#tta#',
    '.#raaa#',
    '..####.',
)
LEATHER = dict(zip('#abrhywlift',(INK,BARK,RUSSET,TAN,HONEY,SUN,IVORY,LIGHT,ICE,FOAM,BLUE)))


def head(c,x,y,tilt=0):
    """Back of the pilot's head. y is measured from the highest ear."""
    b=c.rect
    for side in (-1,1):
        c.stamp(x+side*17,y+max(0,side*tilt),EAR,FUR_PALETTE,side>0)
        b(x-16 if side<0 else x+9,y+11,8,4,INK)
        b(x-15 if side<0 else x+9,y+11,7,4,FUR)
    spans=[5,8,10,12,13,14,15,15,16,16,16,16,16,15,15,17,16,15,14,16,15,13,11,9,6]
    for j,radius in enumerate(spans):
        yy=y+5+j
        b(x-radius,yy,2*radius+1,1,INK)
        if j not in (0,24):
            r=radius-(3 if j in (16,20) else 1)
            b(x-r,yy,2*r+1,1,APRICOT if j<5 else FUR if j<21 else COPPER)
        if 3<=j<=9:
            b(x-13,yy,27,1,APRICOT if j<5 else FUR)
    b(x-6,y+6,11,1,BUTTER)
    for side in (-1,1):
        def mark(a,j,w,h,col):
            b(x+(a if side==1 else -a-w+1),y+j,w,h,col)
        mark(8,7,4,2,COPPER)
        mark(7,9,3,2,COPPER)
        mark(7,11,2,1,COPPER)
        mark(13,19,2,2,COPPER)
        mark(10,21,5,1,COPPER)
        mark(9,22,4,1,COPPER)
        mark(10,24,5,1,IVORY)
        mark(8,25,5,1,IVORY)
        mark(5,26,6,1,IVORY)
        mark(5,27,4,1,PEACH)
        mark(12,23,3,1,IVORY)
    b(x-2,y+6,5,1,TAN)
    b(x-2,y+7,5,3,COPPER)
    b(x-1,y+10,3,2,COPPER)
    b(x,y+12,1,1,COPPER)
    c.stamp(x-15,y+13,STRAP,LEATHER)
    for side in (-1,1):
        c.stamp(x+side*18,y+12,GOGGLE,LEATHER,side>0)
    b(x-3,y+21,7,1,COPPER)
    b(x-2,y+22,5,2,COPPER)
    b(x-1,y+24,3,1,COPPER)


PACK = (
    '..#############..',
    '.#rhhhhhhhhhhhr#.',
    '#ahwwhhhhhhyhhha#',
    '#rhrrrrrrrrrrrra#',
    '#rrrrrrrrrrrrrra#',
    '#arrbbbyyybbbrra#',
    '#baabhyywyyhbaab#',
    '#baabbhywyhbbaab#',
    '#rraabhywyhbaarb#',
    '#rraaabbybbbaarr#',
    '#rrrrrrrrrrrrrrb#',
    '.#bbbbbbbbbbbbb#.',
    '..#############..',
)
BOOT = (
    '..######..',
    '.#bbrrbb#.',
    '.#ddddda#.',
    '#bllllldb#',
    '#dvvslsdd#',
    '#dsssssda#',
    '#dssssdda#',
    '#bddddddb#',
    '.#aaaaaa#.',
    '..######..',
)
HEEL = (
    '...#####..',
    '..#rrrrr#.',
    '.#bbbbbbb#',
    '.#llldddd#',
    '#saaaaaad#',
    '#avvssssa#',
    '#assssssa#',
    '#ahhhhssa#',
    '#asssssda#',
    '#bhhhhhhb#',
    '.#bbbbbb#.',
    '..######..',
)
SHOE=dict(zip('#abrdlsvh',(INK,BARK,RUSSET,TAN,DEEP,SLATE,SLATE,LILAC,HONEY)))


def leg(c,x,hip,side,foot,spread,lift):
    heel=x+side*spread
    line=[(x+side*4,hip),(heel-side,(hip+foot-4)//2),(heel,foot-5)]
    for radius,col in [(4,INK),(3,NAVY),(2,BLUE)]:
        c.stroke(line,radius,col)
    c.stamp(heel-4 if side==-1 else heel+4,foot-(11 if lift else 9),
            HEEL if lift else BOOT,SHOE,side==1)


def wing(c,x,y,side,dx,dy):
    a=(x+side*8,y)
    b=(x+side*((8+dx)//2+1),y+dy//2+2)
    p=(x+side*dx,y+dy)
    for size,col in [(5,INK),(4,BLUE),(3,JADE)]:
        c.stroke([a,b,p],size,col)
    c.stroke([(a[0],a[1]-1),(b[0],b[1]-2),(p[0],p[1]-2)],1,FOAM)
    c.disk(*p,4,INK)
    c.disk(*p,3,BARK)
    c.disk(p[0]-1,p[1]-1,2,RUSSET)
    c.rect(p[0]-2,p[1]-2,3,1,HONEY)


def torso(c,x,y,phase):
    for j,r in enumerate((7,9,10,11,10,10,10,10,10,10,10,11,12,12,11,10,8)):
        c.rect(x-r,y+j,2*r+1,1,INK)
        if 0<j<16:
            c.rect(x-r+1,y+j,2*r-1,1,NAVY if j>=14 else BLUE)
            c.rect(x-r+1,y+j,r,1,JADE if j<13 else BLUE)
    for s in (-1,1):
        c.stroke([(x+9*s,y+2),(x+6*s,y+9)],1,BARK)
        c.rect(x+9*s-1,y+4,2,2,HONEY)
        c.rect(x+9*s-1,y+12,2,1,FOAM)
    c.stamp(x-8+phase,y+2,PACK,LEATHER)


def kerchief(c,x,y,phase):
    # The free end lags the motion of the knot by a quarter cycle.
    top=(0,-3,-5,-4,-2,1,4,3)
    r=(2,1,1,0,-1,-2,-1,1)[phase]
    for j in range(26):
        dy=y+round((4+top[phase])*j/25+r*j*(25-j)/156)
        span=3 if j<=6 else 4 if j<=19 else (4,4,3,3,2,1)[j-20]
        px=x-4-j
        c.rect(px,dy-span,1,2*span+1,INK)
        if span>1:
            c.rect(px,dy-span+1,1,2*span-1,DARK_RED)
            c.rect(px,dy-span+1,1,span,RED)
            if 8<j<20:
                c.rect(px,dy-span+1,1,1,CORAL)
    c.rect(x-10,y-3,21,6,INK)
    c.rect(x-9,y-2,19,4,DARK_RED)
    c.rect(x-8,y-2,16,2,RED)
    c.rect(x-8,y-2,8,1,CORAL)
    c.rect(x-5,y+1,13,1,PORT)
    c.rect(x-10,y-1,5,3,RED)


def tail(c,x,y,wave,outward):
    pts=[(x,y),(x+5,y),(x+10,y+wave),(x+15,y-1+wave),
         (x+17+outward,y-4+wave),(x+18+outward,y-8+wave),(x+20+outward,y-11+wave)]
    c.stroke(pts,4,INK)
    for i in range(6):
        c.stroke(pts[i:i+2],3,(COPPER,FUR,RUSSET,FUR,RUSSET,PEACH)[i])
        c.stroke(pts[i:i+2],2,(FUR,APRICOT,TAN,APRICOT,TAN,IVORY)[i])
    c.rect(pts[-1][0]-1,pts[-1][1]-2,3,2,LIGHT)
    c.rect(x+1,y-2,3,1,BUTTER)


def runner(index=0,pose='run'):
    c=Canvas()
    # Track left and right foot contact plus flight separately; the scarf
    # and brush keep moving when two adjacent poses share a contact point.
    if pose=='idle':
        y,sway,feet,arms=3,0,[(62,5,False)]*2,[(13,7)]*2
    elif pose=='jump':
        y,sway=(2,3,6)[index],0
        feet=[[(58,5,False),(52,8,True)],[(54,7,True),(54,7,True)],
              [(55,8,True),(62,6,False)]][index]
        arms=[[(20,-7),(20,-4)],[(22,-3),(22,-3)],[(18,3),(17,5)]][index]
    else:
        y=(5,4,2,3)[index%4]
        sway=(-1,-1,0,1,1,1,0,-1)[index]
        stride=((62,5,False),(62,5,False),(60,6,True),(56,7,True),
                (55,8,True),(54,8,True),(56,7,False),(60,5,False))
        swing=((13,8),(14,7),(15,4),(16,1),(16,0),(15,0),(14,4),(13,7))
        feet=[stride[index],stride[(index+4)%8]]
        arms=[swing[index],swing[(index+4)%8]]
    x=32+sway
    hip=y+41
    for s,foot in zip((-1,1),feet):
        leg(c,x,hip,s,*foot)
    for s,arm in zip((-1,1),arms):
        wing(c,x,y+32,s,*arm)
    torso(c,x,y+27,-sway)
    head(c,x,y,sway)
    kerchief(c,x,y+28,index)
    tail(c,x,hip+1,(-3,-4,-3,-1,0,1,2,0)[index],(0,-1,-2,-1,0,2,1,0)[index])
    return c.rows


def slide():
    # Knees forward, head tucked between shoulders, satchel tipped upwards.
    c=Canvas()
    for s in (-1,1):
        c.stamp(32+s*18,45,BOOT,SHOE,s>0)
        wing(c,32,53,s,17,4)
    torso(c,32,46,0)
    crouch=Canvas()
    head(crouch,32,0)
    for j,line in enumerate([0,2,4,5,6,7,8,9,10,11,12,14,15,16,17,18,20,22,24,26,27]):
        for i,color in enumerate(crouch.rows[line]):
            if color>=0:
                c.rows[37+j][i]=color
    kerchief(c,32,53,2)
    c.stamp(24,55,PACK[:6]+PACK[-2:],LEATHER)
    tail(c,34,56,0,1)
    return c.rows


def crash():
    c=Canvas()
    for s in (-1,1):
        wing(c,32,47,s,20,-2)
        leg(c,32,53,s,62,12,True)
    torso(c,32,45,0)
    tail(c,36,56,-1,2)
    head(c,32,21)
    c.rect(19,34,27,8,FUR)
    c.rect(28,39,9,7,FUR)
    for s in (-1,1):
        x=32+s*7
        c.disk(x,42,5,IVORY)
        c.rect(x-5,42,11,3,IVORY)
        c.stroke([(x-3,36),(x+2,41)],0,INK)
        c.stroke([(x-2,36),(x+3,41)],0,INK)
        c.stroke([(x+3,36),(x-2,41)],0,INK)
        c.stroke([(x+2,36),(x-3,41)],0,INK)
        c.rect(30+s*10,42,4,2,CORAL)
    c.rect(27,41,11,7,IVORY)
    c.rect(30,41,5,2,BARK)
    c.rect(31,43,3,4,PORT)
    c.rect(32,45,2,2,RED)
    kerchief(c,32,49,1)
    c.disk(32,54,3,INK)
    c.disk(32,54,2,HONEY)
    c.rect(31,52,2,2,IVORY)
    return c.rows


def sprites():
    cells={f'run{i}':runner(i) for i in range(8)}
    cells.update({f'jump{i}':runner(i,'jump') for i in range(3)})
    cells.update(slide=slide(),crash=crash(),idle=runner(0,'idle'))
    return cells
