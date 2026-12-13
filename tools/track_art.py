"""Original pixel art for the skyway, drawn once into immutable Flash assets."""

from math import sqrt

INK, NIGHT, INDIGO = 0x221835, 0x342346, 0x353458
SLATE, ROCK, BLUE, PALE, WHITE = 0x465079, 0x57729A, 0x80A7BB, 0xB0D0CB, 0xFFF6D3
COPPER, AMBER, GOLD, LEMON = 0x8C4435, 0xDF762F, 0xFFBB32, 0xFFF092
DEEP, PETROL, TEAL, CYAN, MINT = 0x16314B, 0x205268, 0x1F8690, 0x24E4DB, 0xAEFFF0
RUBY, RED, CORAL, PEACH = 0x842B43, 0xCC373F, 0xFF5B38, 0xFF9751


class Tile:
    def __init__(self, w, h):
        self.w = w
        self.rows = [[-1] * w for _ in range(h)]

    def rect(self, x, y, w, h, c):
        assert 0 <= x <= self.w - w and 0 <= y <= len(self.rows) - h
        for i in range(y, y + h):
            self.rows[i][x:x+w] = [c] * w

    def band(self, x, y, height, c):
        self.rect(x, y, self.w - 2*x, height, c)

    def pair(self, x, y, w, h, a, b=None):
        self.rect(x, y, w, h, a)
        self.rect(self.w - x - w, y, w, h, a if b is None else b)

    def pattern(self, x, y, graphic, colors, mirror=False):
        for j, row in enumerate(graphic):
            for i, key in enumerate(row):
                if key in colors:
                    put = self.pair if mirror else self.rect
                    put(i+x, j+y, 1, 1, colors[key])

    def slab(self, x, y, width, height, palette):
        """Long horizontal beam with a lit chamfer and shaded lower lip."""
        shade, face, trim, cap = palette
        self.rect(x+1, y, width-2, height, INK)
        self.rect(x, y+1, width, height-2, INK)
        self.rect(x+1, y+2, width-2, height-4, shade)
        self.rect(x+2, y+1, width-4, height-4, face)
        self.rect(x+2, y+1, width-4, 2, cap)
        self.rect(x+1, y+3, width-3, 1, trim)
        self.rect(x+2, y+4, 1, height-7, trim)


STONE = (INDIGO, SLATE, ROCK, BLUE)
BRASS = (COPPER, AMBER, GOLD, LEMON)
JADE = (DEEP, PETROL, TEAL, CYAN)


def moss(t, x, y):
    t.pattern(x, y, (
        '....000..00',
        '..0011200200',
        '.01223213210',
        '01332122332100',
        '12221331222110',
        '0211100110110',
        '.010...100.10',
        '.00....10..0',
        '.......0',
    ), {'0': 0x165055, '1': 0x1C8068, '2': 0x5AB653, '3': 0xB8E15A})


def sentinel():
    t = Tile(60, 70)
    # A heavy layered plinth.
    t.band(6, 26, 36, INK)
    t.band(8, 45, 16, INDIGO)
    t.band(11, 50, 9, SLATE)
    t.pair(10, 48, 5, 12, COPPER)
    t.pair(10, 51, 4, 9, GOLD, AMBER)
    t.pair(11, 52, 1, 7, LEMON, GOLD)
    t.slab(0, 60, 60, 10, STONE)
    t.slab(3, 56, 54, 8, BRASS)
    t.pair(5, 65, 16, 1, ROCK, INDIGO)
    t.pair(5, 66, 3, 1, BLUE, SLATE)
    t.rect(44, 65, 3, 2, INDIGO)
    for y, w in enumerate((2, 4, 6, 8, 6, 4, 2)):
        t.band(30-w, 53+y, 1, INK)
        if w > 2:
            t.band(32-w, 53+y, 1, GOLD if y <= 3 else AMBER)

    # Pointed ears and mineral planes.
    for i in range(20):
        x = 7 - i//4
        n = i + 3
        t.pair(x, i, n, 1, INK)
        if i >= 2:
            t.pair(x+2, i, n-4, 1, BLUE, ROCK)
            t.pair(x+2, i, 2, 1, PALE, BLUE)
        if i >= 6:
            t.pair(x+5, i, n-9, 1, NIGHT)
        if i >= 9:
            t.pair(x+6, i, n-12, 1, SLATE, INDIGO)
    for j, x in enumerate((20, 17, 14, 11, 9, 7, 6, 5, 4, 3, 2, 2, 1, 1, 0)):
        t.band(x, 8+j, 1, INK)
        if j >= 2:
            t.band(x+3, 8+j, 1, BLUE if j < 8 else ROCK)
            t.pair(x+3, 8+j, 3, 1, PALE, ROCK)
    t.band(0, 23, 11, INK)
    t.band(2, 22, 11, SLATE)
    t.band(2, 22, 2, ROCK)
    t.pair(2, 20, 5, 10, BLUE, ROCK)
    t.pair(2, 20, 2, 7, PALE, SLATE)
    for j in range(22):
        x = min(23, max(0, (j-6)*4//3))
        t.band(x, 33+j, 1, INK)
        t.band(x+2, 33+j, 1, INDIGO)
        if j < 18:
            t.pair(x+2, 33+j, 5, 1, ROCK, SLATE)
            t.band(x+7, 33+j, 1, SLATE)
    # Headpiece: split diadem with a cabochon.
    for j in range(12):
        width = 3 + min(j, 11-j)
        t.band(30-width, 10+j, 1, NIGHT)
        if 0 < j < 11:
            t.band(32-width, 10+j, 1, LEMON if j < 5 else AMBER)
        if 2 <= j < 10:
            t.band(34-width, 10+j, 1, CYAN if j < 6 else TEAL)
    # Deeply etched sockets, light sources and stone brows.
    for i in range(20):
        x, y = 6+i, 22 + (i*7)//20
        depth = min(12, 4 + i*2, 23-i)
        t.pair(x, y-4, 1, depth+6, INK)
        t.pair(x, y-7, 1, 6, ROCK, SLATE)
        t.pair(x, y-7, 1, 2, PALE, BLUE)
        t.pair(x, y-5, 1, 3, BLUE, ROCK)
        if 2 <= i < 18:
            t.pair(x, y+1, 1, depth-3, RUBY)
        if 3 <= i < 17:
            h = min(i-1, 18-i, 7)
            t.pair(x, y+1, 1, h, 0xFF4745)
            t.pair(x, y+1, 1, max(1, h-2), 0xFF9645)
        if 7 <= i <= 12:
            t.pair(x, y+1, 1, 4, 0xFFF499)
        if i in (10, 11):
            t.pair(x, y+1, 1, 5, WHITE)
    t.band(28, 24, 8, BLUE)
    t.band(29, 24, 6, PALE)
    for y in (34, 39):
        t.pair(4, y, 7, 2, INDIGO)
        t.pair(6, y+2, 6, 1, BLUE, ROCK)
    # Angular whisker pads, nose and two incised fangs.
    t.pattern(15, 33, (
        '..........kkkkk',
        '........kkghhhh',
        '......kkaggghhh',
        '....kkbbkkggghh',
        '..kkbppppkkkkkk',
        '.kbpppppppkkkbb',
        'kbpppbbbbbpppkk',
        'kbbpppbbbpppbbk',
        '.kbbbppppppbbkk',
        '..kkbbbbbbbkkka',
        '....kkkkkkkaaak',
        '....kpppkkaaaaa',
        '....kbpbkaaaaaa',
        '.....kbkaaaaaaa',
        '.....kkaaaaaaaa',
    ), dict(k=INK, g=AMBER, h=LEMON, b=BLUE, p=PALE, a=INDIGO), True)
    t.band(24, 49, 2, ROCK)
    t.band(26, 49, 1, BLUE)
    for x, y in ((43, 12), (4, 49), (39, 56)):
        moss(t, x, y)
    return t.rows


def arrow(t, cx, top, half, height, down, colors):
    """A single bold chevron with inset highlight, wide enough to survive scaling."""
    rim, bevel, core = colors
    for i in range(-half, half):
        k = i if i >= 0 else -1-i
        y = top + (half-1-k if down else k)*2//3
        t.rect(cx+i, y, 1, height, rim)
        if k + 1 < half:
            t.rect(cx+i, y+1, 1, height-2, bevel)
            t.rect(cx+i, y+1, 1, height-4, core)


def hurdle():
    t = Tile(64, 26)
    t.pair(2, 11, 10, 15, INK)
    t.pair(4, 15, 6, 9, COPPER)
    t.pair(4, 19, 3, 4, AMBER)
    t.pair(4, 22, 6, 2, GOLD)
    t.slab(0, 0, 64, 22, (RUBY, RED, CORAL, PEACH))
    t.band(1, 4, 2, CORAL)
    t.band(3, 1, 1, 0xFFCE6C)
    t.pair(1, 2, 5, 17, COPPER)
    t.pair(1, 1, 4, 17, GOLD, AMBER)
    t.pair(1, 1, 4, 3, LEMON, GOLD)
    t.pair(2, 8, 2, 3, RUBY)
    t.pair(2, 8, 2, 1, WHITE)
    t.pair(6, 16, 13, 1, CORAL)
    t.pair(14, 17, 5, 1, RUBY)
    t.pair(7, 2, 12, 1, GOLD)
    t.band(27, 2, 1, PEACH)
    for cx in (14, 50):
        arrow(t, cx, 7, 6, 8, False, (RUBY, AMBER, LEMON))
    arrow(t, 32, 4, 12, 9, False, (0x6E1933, GOLD, WHITE))
    return t.rows


def gate():
    t = Tile(66, 78)
    t.pair(0, 26, 7, 52, INK)
    t.pair(1, 33, 5, 44, PETROL)
    t.pair(1, 45, 2, 31, TEAL)
    t.pair(2, 48, 1, 24, CYAN)
    for y in (46, 70, 74):
        t.pair(0, y, 7, 4, INK)
        t.pair(1, y+1, 5, 2, AMBER)
        t.pair(1, y+1, 4, 1, LEMON)
    t.slab(0, 8, 66, 36, (INDIGO, DEEP, PETROL, TEAL))
    t.band(2, 15, 24, DEEP)
    t.band(6, 13, 2, INK)
    t.band(2, 40, 1, TEAL)
    t.band(17, 41, 1, CYAN)
    t.pair(2, 17, 1, 15, TEAL)
    t.pair(3, 16, 5, 1, TEAL)
    t.pair(13, 36, 9, 2, PETROL)
    t.pair(16, 36, 6, 1, TEAL)
    for j in range(10):
        y = min(j, 7)
        t.pair(3+j, 38-y//2, 1, 7-j//2, INK)
        t.pair(3+j, 38-y//2, 1, 4-j//2, AMBER)
        if j < 8:
            t.pair(3+j, 38-y//2, 1, 1, GOLD)
    for cx in (12,54):
        arrow(t, cx, 17, 8, 9, True, (PETROL, TEAL, CYAN))
    arrow(t, 33, 16, 14, 12, True, (0x09203C, 0x18CBC8, MINT))
    for x in range(33):
        y = min(6, x*2//3)
        t.pair(x, y, 1, 8, INK)
        t.pair(x, y+2, 1, 4, PETROL)
        t.pair(x, y+1, 1, 2, TEAL)
        t.pair(x, y+5, 1, 1, GOLD)
        if x % 5 == 1:
            t.pair(x, y+1, 1, 3, CYAN)
    t.slab(27, 2, 12, 12, BRASS)
    t.band(30, 5, 6, DEEP)
    t.band(31, 6, 4, CYAN)
    return t.rows


def medallion(phase):
    t = Tile(24, 24)
    # Reflect the front face through a side view. The rim stays thick.
    r = (9.5, 8, 4.5, 0.5, 4.5, 8)[phase]
    side = 1 if phase <= 3 else -1
    shift = (0, 1, 2, 2, 2, 1)[phase]
    for y in range(24):
        dy = y - 11.5
        edge = sqrt(max(0, 1-(dy/11.5)**2))
        for x in range(24):
            dx = x - 11.5
            if abs(dx) <= (r+1.5)*edge + shift:
                t.rect(x, y, 1, 1, 0x6A3232)
            if abs(dx) < (r+0.5)*edge + shift and abs(dy)<10.5:
                t.rect(x, y, 1, 1, (GOLD, AMBER, COPPER)[(y//3)%3])
            u = (dx + side*shift)/r
            d = u*u + (dy/10.0)**2
            if d > 1 or phase == 3:
                continue
            col = 0xA9500B
            if d < 0.9:
                col = LEMON if u+dy/10 < 0.35 else 0xFFA01F
            if d < 0.58:
                col = 0xC4650E
            if d < 0.39:
                col = 0xFFB221
            # Bright four-point star, using concave edges for a distinct glint.
            if abs(u) <= (0.55, 0.35, 0.235, 0.15, 0.12, 0.08, 0, 0, 0, 0, 0, 0)[int(abs(dy))]:
                col = WHITE
            t.rect(x,y,1,1,col)
    if phase == 3:
        t.rect(10, 2, 2, 19, GOLD)
        t.rect(11, 3, 1, 11, LEMON)
        t.rect(10, 5, 2, 5, WHITE)
    if phase in (0,1,5):
        x = (5, 9, 0, 0, 0, 18)[phase]
        t.rect(x-2, 5, 5, 1, WHITE)
        t.rect(x, 3, 1, 5, WHITE)
    return t.rows


def lantern():
    t = Tile(34, 66)
    t.band(11, 35, 26, INK)
    t.band(12, 39, 20, SLATE)
    t.rect(12, 42, 2, 16, BLUE)
    t.rect(20, 42, 1, 16, INDIGO)
    t.band(15, 45, 8, INDIGO)
    t.band(16, 46, 5, CYAN)
    t.slab(6, 57, 22, 9, STONE)
    t.slab(9, 52, 16, 8, JADE)
    t.slab(1, 33, 32, 8, JADE)
    t.slab(5, 29, 24, 8, BRASS)
    t.band(5, 16, 17, INK)
    t.band(7, 17, 14, COPPER)
    for y in range(18,31):
        d = abs(y-25)
        t.band(8,y,1,RED if d > 4 else CORAL)
        t.band(9+d//2,y,1,AMBER)
        t.band(10+d//2,y,1,GOLD)
        if d < 6:
            t.band(11+d//2,y,1,LEMON)
        if d < 4:
            t.band(14+d//2,y,1,WHITE)
    t.pair(6, 17, 1, 14, GOLD, AMBER)
    t.band(11, 19, 1, 0xFFBB4D)
    t.pair(8, 20, 1, 10, RED, RUBY)
    t.slab(2, 11, 30, 10, BRASS)
    t.pair(4, 30, 2, 3, INK)
    t.pair(3, 32, 4, 2, COPPER)
    t.pair(4, 32, 1, 1, LEMON)
    # Bent eaves and gold finial.
    for x in range(17):
        y = min(12, 8+x) - max(0,x-7)
        t.pair(x, y, 1, 18-y, INK)
        if x == 0:
            continue
        t.pair(x, y+1, 1, 16-y, PETROL)
        t.pair(x, y+2, 1, 2, TEAL)
        if x % 4 == 2:
            t.pair(x, y+1, 1, 3, CYAN, TEAL)
        t.pair(x, 16, 1, 1, DEEP)
    for i in range(6):
        t.pair(11-i, 9+i, 2, 1, TEAL, DEEP)
        t.pair(13-i//2, 7+i, 2, 1, PETROL, TEAL)
    t.pair(12, 14, 5, 2, DEEP)
    t.pair(2, 13, 4, 1, TEAL)
    t.pair(3, 16, 4, 1, GOLD)
    t.pattern(13, 0, (
        '...kk...',
        '..kyyk..',
        '.kyyggk.',
        '.kyggak.',
        '..kgak..',
        '.kkkkkk.',
        'kyygggak',
        '.kkkkkk.',
    ),dict(k=INK, y=LEMON, g=GOLD, a=AMBER))
    return t.rows


def sprites():
    art = dict(block=sentinel(), hurdle=hurdle(), gate=gate(), beacon=lantern())
    art.update({'coin'+str(p): medallion(p) for p in range(6)})
    return art
