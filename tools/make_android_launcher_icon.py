"""Original typographic Android icon: owned KH wordmark plus plain game title.
EB Garamond variable font (SIL OFL 1.1), procedural color/shapes and restrained
distress only. No original print-ad art, game pixels or official title logo.
"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
import random

root=Path(__file__).resolve().parents[1]
game=root/"games"/"hail-to-the-king"
source=root/"assets"/"killers-heaven-logo.png"
target=game/"android"/"res"/"drawable-nodpi"/"kh_launcher.png"
font_path=game/"tools"/"fontpack"/"EBGaramond.ttf"
def face(sz):
    f=ImageFont.truetype(str(font_path),sz,layout_engine=ImageFont.Layout.BASIC)
    f.set_variation_by_axes([800])
    return f
icon=Image.new("RGBA",(512,512),(15,15,19,255))
d=ImageDraw.Draw(icon)
# Original editorial design: irregular crimson accent shapes, not game art.
d.polygon([(0,0),(512,0),(512,21),(60,42),(0,69)],fill=(137,21,36,255))
d.polygon([(0,512),(512,512),(512,471),(440,488),(0,491)],fill=(117,17,31,255))
d.line([(29,77),(29,455)],fill=(86,30,37,255),width=4)
d.line([(483,54),(483,461)],fill=(86,30,37,255),width=4)
d.polygon([(72,174),(442,165),(430,177),(60,180)],fill=(191,38,52,255))
def title(text,y,size,width,color,seed):
    f=face(size)
    b=d.textbbox((0,0),text,font=f,stroke_width=1)
    while b[2]-b[0]>width:
        size-=1; f=face(size); b=d.textbbox((0,0),text,font=f,stroke_width=1)
    m=Image.new("L",(512,512)); md=ImageDraw.Draw(m)
    md.text((256-(b[0]+b[2])/2,y-(b[1]+b[3])/2),text,font=f,fill=255,stroke_width=1)
    # Fine sparse scratches give subtle texture at large size without harming small-size strokes.
    rng=random.Random(seed)
    x0,y0,x1,y1=m.getbbox()
    for i in range(95):
        x=rng.randrange(x0,x1); yy=rng.randrange(y0,y1)
        if m.getpixel((x,yy))>210: md.line((x,yy,x+rng.randrange(1,4),yy),fill=rng.randrange(70,155),width=1)
    ink=Image.new("RGBA",(512,512),color);ink.putalpha(m);icon.alpha_composite(ink)
title("EVIL DEAD",111,105,410,(255,241,221,255),415)
title("HAIL TO",222,85,370,(255,241,221,255),832)
title("THE KING",290,85,404,(255,241,221,255),169)
# Intact owner wordmark, on neutral off-white backing.
d=ImageDraw.Draw(icon)
d.rounded_rectangle((60,346,451,446),radius=8,fill=(249,244,234,255))
logo=Image.open(source).convert("RGBA");w=355;h=round(logo.height*w/logo.width)
logo=logo.resize((w,h),Image.Resampling.LANCZOS)
icon.alpha_composite(logo,((512-w)//2,(346+446-h)//2))
target.parent.mkdir(parents=True,exist_ok=True)
icon.save(target,optimize=True)
