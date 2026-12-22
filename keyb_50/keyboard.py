# fx-CG50 / Graph 90+E keyboard, DB50X key planes, approximate physical layout (mm)
#   python3 keyb_50/keyboard.py      # -> keyb_50/DB50X-keyboard-300dpi.png (300 dpi)
from PIL import Image, ImageDraw, ImageFont
import math, sys
K = float(sys.argv[1]) if len(sys.argv) > 1 else 300 / 25.4  # pixels per mm (300 dpi)
OUT = sys.argv[2] if len(sys.argv) > 2 else 'keyb_50/DB50X-keyboard-300dpi.png'
TTF = 'fonts/FogSans-ddd.ttf'                 # run from the top of the repository
def F(mm): return ImageFont.truetype(TTF, max(6, round(mm*K)))
# ℤ ℚ ℝ ℂ : drawn from one font (FogSans has no ℤ)
SYM = '/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'
def ST(t, col=None):
    # double-struck letters are thin: thicker stroke, same colour
    if any(c in 'ℤℚℝℂ' for c in t):
        return {'stroke_width': max(1, round(K / 12)), 'stroke_fill': col or BLUE}
    return {}
def TF(t, f):
    if any(c in 'ℤℚℝℂ' for c in t):
        return ImageFont.truetype(SYM, round(f.size * 1.1))
    return f
fP, fL = F(3.4), F(2.6)
BG=(255,255,255); KEY=(228,228,228); FKEY=(200,200,200); EDGE=(130,130,130)
BLACK=(0,0,0); YEL=(214,160,0); BLUE=(25,90,215)
WMM, HMM = 84, 109
img = Image.new('RGB', (round(WMM*K), round(HMM*K)), BG); d = ImageDraw.Draw(img)
def P(x, y): return (x*K, y*K)

LMAX = 3.0                              # label font, mm (largest)
def label_fits(size, x0, x1, s, s2, a, m=0.4):
    # True if the labels of one key fit above it at that font size
    f = F(size)
    w = sum(d.textlength(t, font=TF(t, f))/K for t in (s, s2, a) if t)
    gaps = 0.8 * (sum(1 for t in (s, s2, a) if t) - 1)
    return w + max(0, gaps) <= (x1 - m) - (x0 + m)

def row_font(keys, m=0.4, top=LMAX):
    # Largest label size (mm) that fits every key of a row
    size = top
    while size > 1.8 and not all(label_fits(size, *k, m=m) for k in keys):
        size -= 0.1
    return F(size)

TIGHT = {'Base', 'Pow', '√x', 'y^x', '1/x', 'Stk'}   # symbols: yellow next to blue
def labels(x0, y0, x1, s, s2, a, fL, m=0.4, p=None):
    # Printed above the key: yellow left, blue then alpha (black) right
    yt = y0 - 0.4
    xr = x1-m
    if a:
        d.text(P(xr, yt), a, font=fL, fill=BLACK, anchor='rd')
        xr -= d.textlength(a, font=fL)/K + 0.8
    if s2:
        d.text(P(xr, yt), s2, font=TF(s2, fL), fill=BLUE, anchor='rd', **ST(s2))
        xb = xr - d.textlength(s2, font=TF(s2, fL))/K - 0.8
    else:
        xb = xr
    if s:
        if p in TIGHT:
            d.text(P(xb, yt), s, font=TF(s, fL), fill=YEL, anchor='rd', **ST(s, YEL))
        else:
            d.text(P(x0+m, yt), s, font=TF(s, fL), fill=YEL, anchor='ld')

def key(x0, y0, w, h, p, s=None, s2=None, a=None, face=KEY, fL=None, m=0.4):
    x1, y1 = x0+w, y0+h
    d.rounded_rectangle([*P(x0, y0), *P(x1, y1)], radius=1.2*K, fill=face,
                        outline=EDGE, width=max(1, round(K/6)))
    col = YEL if p == 'Shift' else BLUE if p == 'Shift2' else BLACK
    d.text(P((x0+x1)/2, (y0+y1)/2), p, font=fP, fill=col, anchor='mm')
    if fL: labels(x0, y0, x1, s, s2, a, fL, m, p)

# Row A : F1..F6 (menu keys)
for i in range(6):
    key(2+i*13.4, 4, 11, 5, 'F%d' % (i+1), face=FKEY)

# Rows B, C : 4 keys, cursor pad on the right
rowB = [('Shift',None,None,None),('STO','Modes','Main',None),('VAR','UpDir','Path',None),('Shift2','Casio',None,None)]
rowC = [('α','USR',None,None),('Menu','Mem','Files',None),('Cat','Lib',None,None),('EXIT','Off','Save',None)]
fBC = row_font([(2+i*13.4, 2+i*13.4+11, s, s2, a) for row in (rowB, rowC) for i, (p, s, s2, a) in enumerate(row)])
for r, row in enumerate((rowB, rowC)):
    for i, (p, s, s2, a) in enumerate(row):
        key(2+i*13.4, 14+r*11, 11, 6.5, p, s, s2, a, fL=fBC)

# Cursor pad : B5 left, B6 up, C5 down, C6 right (shift labels inside)
cx, cy, R = 71, 22.7, 10.3
d.ellipse([*P(cx-R, cy-R), *P(cx+R, cy+R)], fill=KEY, outline=EDGE, width=max(1, round(K/6)))
for dx, dy, arrow, lab in ((-1,0,'◀','Last'),(0,-1,'▲','Hist'),(0,1,'▼','Edit'),(1,0,'▶','Char')):
    d.text(P(cx+dx*7.6, cy+dy*7.6), arrow, font=fP, fill=BLACK, anchor='mm')
    d.text(P(cx+dx*3.4, cy+dy*3.6), lab, font=fL, fill=YEL, anchor='mm')

# Rows D, E : 6 function keys
rowD = [('Trig','Angl','Hyp','A'),('Base','ℤ','ℚ','B'),('Pow','ℝ','ℂ','C'),
        ('√x','π','x²','D'),('y^x','x√y','|x|','E'),('1/x','e^x','ln','F')]
rowE = [('Unit',None,'Const','G'),('Solv','Eqns',None,'H'),('Prg','Debug',None,'I'),
        ('Stk','{}','[]','J'),('x⇄y','LastX',None,'K'),("'()",'→Num',None,'L')]
fDE = row_font([(2+i*13.4, 2+i*13.4+11.2, s, s2, a) for row in (rowD, rowE) for i, (p, s, s2, a) in enumerate(row)])
for r, row in enumerate((rowD, rowE)):
    for i, (p, s, s2, a) in enumerate(row):
        key(2+i*13.4, 37+r*10.5, 11.2, 6.8, p, s, s2, a, fL=fDE)

# Rows F .. I : 5 large keys
rowsN = [
 [('7','∫ d',None,'M'),('8','Plot',None,'N'),('9','Graph',None,'O'),('DEL','Undo','Clear',None),('ENTER','"Text"',None,'Cr')],
 [('4','Text',None,'P'),('5','Time',None,'Q'),('6','Stat',None,'R'),('×','Prob',None,'S'),('÷','Fin',None,'T')],
 [('1','Parts',None,'U'),('2','Symb',None,'V'),('3','Alg',None,'W'),('+','Poly',None,'X'),('−','Obj',None,'Y')],
 [('0','Math',None,'Z'),('.','I/O',None,','),('EEX','Show',None,':'),('±','Range',None,';'),('Run','Help',None,'SPC')],
]
fN = row_font([(2+i*16.1, 2+i*16.1+14, s, s2, a) for row in rowsN for i, (p, s, s2, a) in enumerate(row)], top=2.8)
for r, row in enumerate(rowsN):
    for i, (p, s, s2, a) in enumerate(row):
        key(2+i*16.1, 60+r*12.5, 14, 8.2, p, s, s2, a, fL=fN)
print('label mm:', fBC.size/K, fDE.size/K, fN.size/K)
img.save(OUT, dpi=(round(K * 25.4),) * 2)
