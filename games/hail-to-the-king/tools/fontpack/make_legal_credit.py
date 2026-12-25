"""Generate ONLY the project's fixed red credit alpha mask from the local
licensed EB Garamond font. No game texture or original pixels are input.
Coordinates calibrated against the previous independently drawn project line:
4x canvas, weight 560, 41px, baseline 841.36, centered at 640 logical scale.
See EB Garamond OFL included beside the font.
"""
from pathlib import Path
import hashlib
from PIL import Image, ImageDraw, ImageFont
game=Path(__file__).resolve().parents[2]
fontpath=Path(__file__).with_name("EBGaramond.ttf")
assert hashlib.sha256(fontpath.read_bytes()).hexdigest()=="ef9512f92f6d579e5dc75af59a5a4b1b8b47d2eda89e00b954d44520e5369027"
text="RECOMPILED BY KILLERS\u2019 HEAVEN, 2026"
xpos=[205.7,237.6,263.5,295.65,327.55,367.7,394.6,410.5,436.65,461.55,None,506.6,533.5,None,573.55,605.7,622.1,648.5,674.9,700.3,732.45,755.1,None,777.4,812.3,838.45,869.35,899.25,924.4,960.3,None,983.35,1007.25,1030.4,1053.3]
assert len(text)==len(xpos)
f=ImageFont.truetype(str(fontpath),41,layout_engine=ImageFont.Layout.BASIC)
f.set_variation_by_axes([560])
m=Image.new("L",(1280,960));d=ImageDraw.Draw(m)
for ch,x in zip(text,xpos):
    if x is not None:d.text((x,841.36),ch,font=f,fill=255,anchor="ls")
x0,y0,x1,y1=m.getbbox()
assert (x0,y0,x1,y1)==(207,811,1073,848)
data=m.crop((x0,y0,x1,y1)).tobytes()
assert sum(v>0 for v in data)==8765
out=game/"runtime"/"legal_credit_mask.h"
with out.open("w",encoding="ascii",newline="\n") as q:
    q.write("/* Generated text-only alpha; independent EB Garamond/OFL credit glyphs. */\n#pragma once\n#include <stdint.h>\n")
    q.write(f"enum {{ LEGAL_CREDIT_X={x0}, LEGAL_CREDIT_Y={y0}, LEGAL_CREDIT_W={x1-x0}, LEGAL_CREDIT_H={y1-y0} }};\n")
    q.write("static const uint8_t legal_credit_alpha[LEGAL_CREDIT_W*LEGAL_CREDIT_H]={\n")
    for i in range(0,len(data),24):q.write("    "+",".join(str(v) for v in data[i:i+24])+",\n")
    q.write("};\n")
print("independent alpha mask",len(data),"bytes",hashlib.sha256(data).hexdigest())
