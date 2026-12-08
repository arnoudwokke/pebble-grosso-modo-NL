# SPDX-FileCopyrightText: 2026 arnoudwokke
# SPDX-License-Identifier: AGPL-3.0-or-later
"""The pictures of the per-hour level, one per hour: resources/images/hour/.

Puffy, tilted capitals, some of them decorated, with "tussen" and "en" on top.
The watch draws the ruler below them itself (src/c/hour.c). 144x168 only.

Needs Pillow and the OFL fonts Archivo Black and Comic Relief. The pictures
are committed. Run from the project root after changing anything here.
"""
import os

from PIL import Image, ImageDraw, ImageFont, ImageFilter, ImageChops

G = '/usr/share/fonts/truetype/google-fonts/ofl/'
FAT = G + 'archivoblack/ArchivoBlack-Regular.ttf'
COMIC = G + 'comicrelief/ComicRelief-Bold.ttf'
KINDS = ['potlood', 'bloem', 'streep']
HOURS = ['TWAALF', 'ÉÉN', 'TWEE', 'DRIE', 'VIER', 'VIJF', 'ZES', 'ZEVEN', 'ACHT',
         'NEGEN', 'TIEN', 'ELF']
# Per area: picture height; y and height of both hour words; y and size of
# "tussen" and of "en"
AREAS = {'full': (151, 19, 60, 88, 60, -6, 28, 72, 29),
         'quick': (101, 15, 38, 58, 39, -5, 22, 46, 23)}


def letter(ch,w,h):
    f=ImageFont.truetype(FAT,200); b=f.getbbox(ch); P=24
    im=Image.new('L',(b[2]-b[0]+2*P,b[3]-b[1]+2*P),0)
    ImageDraw.Draw(im).text((P-b[0],P-b[1]),ch,font=f,fill=255)
    im=im.filter(ImageFilter.GaussianBlur(5)).point(lambda v:255 if v>118 else 0)  # puffy
    im=im.crop(im.getbbox())
    return im.resize((w,h),Image.LANCZOS).point(lambda v:255 if v>127 else 0)
def pad(m,p=3):
    o=Image.new('L',(m.width+2*p,m.height+2*p),0); o.paste(m,(p,p)); return o
def decorate(m,kind):
    ring_out=m.filter(ImageFilter.MinFilter(5))   # 2 px in
    ring_in=m.filter(ImageFilter.MinFilter(7))    # 3 px in
    res=m.copy(); res.paste(0,(0,0),ImageChops.subtract(ring_out,ring_in))
    d_=Image.new('L',m.size,0); d=ImageDraw.Draw(d_); W,H=m.size
    if kind=='potlood':
        for x,top,lean in [(W*0.22,H*0.52,-3),(W*0.45,H*0.64,1),(W*0.70,H*0.46,3)]:
            d.polygon([(x+lean,top),(x+lean+3,top+6),(x+3-lean,H),(x-3-lean,H),(x+lean-3,top+6)],fill=255)
            d.line([x+lean,top+8,x-lean,H],fill=0)
    elif kind=='bloem':
        for cx,cy,r in [(W*0.3,H*0.25,3),(W*0.68,H*0.72,3),(W*0.3,H*0.8,2),(W*0.72,H*0.32,2)]:
            for dx,dy in [(0,-r),(r,0),(0,r),(-r,0)]: d.ellipse([cx+dx-2,cy+dy-2,cx+dx+2,cy+dy+2],fill=255)
            d.point((cx,cy),fill=0)
    elif kind=='streep':
        for k in range(3):
            y=H*0.22+k*5; d.line([0,y+W*0.35,W,y-W*0.15],fill=255,width=2)
        for x,y in [(0.3,0.7),(0.55,0.78),(0.72,0.66),(0.42,0.86),(0.65,0.9)]: d.rectangle([W*x,H*y,W*x+1,H*y+1],fill=255)
    res.paste(0,(0,0),ImageChops.multiply(d_,ring_in))
    return res
KINDS=['potlood','bloem','streep']
def bigword(img,t,y,h,start):
    f=ImageFont.truetype(FAT,200)
    cap=f.getbbox('H')[3]-f.getbbox('H')[1]
    ws=[(f.getbbox(c)[2]-f.getbbox(c)[0])*h/cap for c in t]
    k=min(1.15,(142-2*(len(t)-1))/sum(ws))
    ws=[max(8,int(w*k)) for w in ws]
    x=(144-sum(ws)-2*(len(t)-1))//2
    di=0
    for i,ch in enumerate(t):
        acc = ch=='É'
        hh=h+9 if acc else h
        m=pad(letter(ch,ws[i],hh))
        if len(t) == 1 or (t == '1337' and i == 3):    # the countdown
            m = decorate(m, 'bloem')
        if i%2==(1 if start==0 else 0) and ch not in 'IWAT13':
            m=decorate(m,KINDS[(start+di)%3]); di+=1
        m=m.rotate([-5,4,-3,5,-4,3][i%6],resample=Image.BICUBIC).point(lambda v:255 if v>127 else 0)
        dy=[0,2,0,1,0,2][i%6]-(9 if acc else 0)
        img.paste(0,(x-3,y-3+dy),m.filter(ImageFilter.MaxFilter(3)))
        img.paste(255,(x-3,y-3+dy),m)
        x+=ws[i]+2
def small(img,t,x,y,size,angle):
    f=ImageFont.truetype(COMIC,size); b=f.getbbox(t)
    m=Image.new('L',(b[2]-b[0]+4,b[3]-b[1]+4),0); ImageDraw.Draw(m).text((2-b[0],2-b[1]),t,font=f,fill=255)
    m=m.rotate(angle,expand=True,resample=Image.BICUBIC).point(lambda v:255 if v>110 else 0)
    if x<0: x=144-m.width+x
    img.paste(255,(x,y),m)
def front(c,t,x,y,size,angle):
    """A small word on top of the numbers, with a black edge to stay readable."""
    w=Image.new('L',(144,168),0); small(w,t,x,y,size,angle)
    w=w.point(lambda v:255 if v>127 else 0)
    c.paste(0,(0,0),w.filter(ImageFilter.MaxFilter(7)))
    c.paste(255,(0,0),w)


def picture(a, b, area):
    height, y1, h1, y2, h2, ty, ts, ey, es = AREAS[area]
    if 'É' in a:        # keep the accents clear of "tussen"
        extra = 14 if area == 'full' else 10
        y1, h1 = y1 + extra, h1 - extra
    c = Image.new('L', (144, 168), 0)
    bigword(c, a, y1, h1, 0)
    bigword(c, b, y2, h2, 1)
    front(c, 'tussen', 24, ty, ts, 5)
    front(c, 'en', -6, ey, es, -8)
    box = c.point(lambda v: 255 if v > 127 else 0).getbbox()
    assert box[3] <= height, (a, b, area, box)
    return c.crop((0, 0, 144, height)).point(lambda v: 255 if v > 127 else 0).convert('1')


def leet(left, area):
    """13:30-13:36: `left` minutes to 1337; 13:37 (left 0): happy leet."""
    height, y1, h1, y2, h2, ty, ts, ey, es = AREAS[area]
    c = Image.new('L', (144, 168), 0)
    if left:
        bigword(c, str(left), y1 - 2, ey - y1 - 2, 0)
        bigword(c, '1337', y2, h2, 1)
        front(c, 'nog', 8, 1, ts, 5)
        words = Image.new('L', (144, 168), 0)
        size = es - 10
        small(words, 'minuten naar' if left > 1 else 'minuut naar', 8, ey + 2, size, 0)
        words = words.point(lambda v: 255 if v > 127 else 0)
        l, t, r, b = words.getbbox()
        # centred, on a black strip so the numbers do not show between the words
        x = (144 - (r - l)) // 2
        ImageDraw.Draw(c).rectangle([x - 3, t - 3, x + r - l + 2, b + 2], fill=0)
        c.paste(255, (x - l, 0), words)
    else:
        top = (height - h1 - h2 - 6) // 2
        bigword(c, 'HAPPY', top, h1, 0)
        bigword(c, 'LEET', top + h1 + 6, h2, 1)
    box = c.point(lambda v: 255 if v > 127 else 0).getbbox()
    assert box[3] <= height, (left, area, box)
    return c.crop((0, 0, 144, height)).point(lambda v: 255 if v > 127 else 0).convert('1')


os.makedirs('resources/images/hour', exist_ok=True)
for area in AREAS:
    for h in range(12):
        picture(HOURS[h], HOURS[(h + 1) % 12], area).save(
            f'resources/images/hour/{area}_{h}.png')
    for left in range(8):
        leet(left, area).save(f'resources/images/hour/{area}_leet{left}.png')
