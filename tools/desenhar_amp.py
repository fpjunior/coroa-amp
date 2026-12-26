#!/usr/bin/env python3
"""Desenha a arte propria do cabecote, do gabinete e do knob claro (assets/img).
Uso (so para alterar a arte): python3 tools/desenhar_amp.py"""
import base64, io, random
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter
from playwright.sync_api import sync_playwright

OUT = Path(__file__).resolve().parent.parent / "assets" / "img"
random.seed(7)

def uri(img):
    b = io.BytesIO(); img.save(b, "PNG")
    return "data:image/png;base64," + base64.b64encode(b.getvalue()).decode()

def couro(base, size=256):
    """textura de couro: ruido suave com relevo"""
    n = Image.new("L", (size, size))
    n.putdata([random.randint(0, 255) for _ in range(size * size)])
    n = n.filter(ImageFilter.GaussianBlur(1.3))
    relevo = n.filter(ImageFilter.EMBOSS)
    out = Image.new("RGB", (size, size))
    px = []
    for v in relevo.getdata():
        d = (v - 128) * 0.55
        px.append(tuple(max(0, min(255, int(c + d))) for c in base))
    out.putdata(px)
    return out

def trama(size=120, p=10):
    """tela dourada: fios cruzados"""
    s = 4
    im = Image.new("RGB", (size * s, size * s), (38, 34, 20))
    d = ImageDraw.Draw(im)
    for j in range(size // p):
        for i in range(size // p):
            x, y = i * p * s, j * p * s
            cor = random.choice([(150, 122, 62), (170, 140, 74), (128, 104, 52)])
            if (i + j) % 2:
                d.rounded_rectangle((x + 4, y + 10, x + p * s - 4, y + p * s - 10), 8, fill=cor)
            else:
                d.rounded_rectangle((x + 10, y + 4, x + p * s - 10, y + p * s - 4), 8, fill=cor)
    return im.resize((size, size), Image.LANCZOS)

COURO, TRAMA = uri(couro((30, 66, 50))), uri(trama())

DEFS = f"""<defs>
<pattern id="couro" width="256" height="256" patternUnits="userSpaceOnUse"><image href="{COURO}" width="256" height="256"/></pattern>
<pattern id="trama" width="120" height="120" patternUnits="userSpaceOnUse"><image href="{TRAMA}" width="120" height="120"/></pattern>
<linearGradient id="ouro" x1="0" y1="0" x2="0" y2="1">
 <stop offset="0" stop-color="#fbeab0"/><stop offset=".35" stop-color="#d3af5c"/><stop offset=".7" stop-color="#a98539"/><stop offset="1" stop-color="#e3c579"/></linearGradient>
<linearGradient id="luz" x1="0" y1="0" x2="0" y2="1">
 <stop offset="0" stop-color="#fff" stop-opacity=".22"/><stop offset=".18" stop-color="#fff" stop-opacity=".04"/><stop offset=".75" stop-color="#000" stop-opacity=".10"/><stop offset="1" stop-color="#000" stop-opacity=".48"/></linearGradient>
<radialGradient id="foco" cx=".5" cy=".3" r=".8"><stop offset="0" stop-color="#fff" stop-opacity=".12"/><stop offset="1" stop-color="#000" stop-opacity=".34"/></radialGradient>
<linearGradient id="preto" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#08090a"/><stop offset=".12" stop-color="#1c1e1f"/><stop offset="1" stop-color="#0e0f10"/></linearGradient>
<linearGradient id="alca" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#6b4a32"/><stop offset=".45" stop-color="#3f2a1c"/><stop offset="1" stop-color="#1d120b"/></linearGradient>
</defs>"""

def alca(cx, y):
    return f"""<path d="M{cx-170} {y+48} C{cx-150} {y-2} {cx-100} {y+6} {cx} {y+6} C{cx+100} {y+6} {cx+150} {y-2} {cx+170} {y+48}"
 fill="none" stroke="url(#alca)" stroke-width="24" stroke-linecap="round"/>
<rect x="{cx-205}" y="{y+36}" width="72" height="18" rx="9" fill="url(#ouro)"/>
<rect x="{cx+133}" y="{y+36}" width="72" height="18" rx="9" fill="url(#ouro)"/>"""

def corpo(x, y, w, h, r=34):
    cantos = ""
    for cx, cy, sx, sy in ((x, y, 1, 1), (x + w, y, -1, 1), (x, y + h, 1, -1), (x + w, y + h, -1, -1)):
        cantos += f"""<g transform="translate({cx},{cy}) scale({sx},{sy})">
<path d="M0 {r} Q0 0 {r} 0 L76 0 Q70 30 40 40 Q30 70 0 76 Z" fill="url(#ouro)" stroke="#6d5322" stroke-width="2"/>
<circle cx="22" cy="22" r="6" fill="#8a6b2c"/><circle cx="21" cy="21" r="3" fill="#f6e3a6"/></g>"""
    pes = "".join(f'<rect x="{px}" y="{y+h-4}" width="70" height="28" rx="9" fill="#101010"/>' for px in (x + 90, x + w - 160))
    return f"""{pes}<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{r}" fill="url(#couro)"/>
<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{r}" fill="url(#luz)"/>{cantos}"""

def filete(d):
    return f"""<path d="{d}" fill="none" stroke="#000" stroke-opacity=".5" stroke-width="10"/>
<path d="{d}" fill="none" stroke="url(#ouro)" stroke-width="5"/>"""

def ret(x, y, w, h, r):
    return f"M{x+r} {y} H{x+w-r} Q{x+w} {y} {x+w} {y+r} V{y+h-r} Q{x+w} {y+h} {x+w-r} {y+h} H{x+r} Q{x} {y+h} {x} {y+h-r} V{y+r} Q{x} {y} {x+r} {y} Z"

def placa(cx, cy, k=1.0):
    """placa dourada recortada, com coroa - marca propria"""
    return f"""<g transform="translate({cx},{cy}) scale({k})">
<path d="M-210 -34 Q-190 -52 -160 -50 L-52 -50 Q0 -92 52 -50 L160 -50 Q190 -52 210 -34 Q232 0 210 34 Q190 52 160 50 L-160 50 Q-190 52 -210 34 Q-232 0 -210 -34 Z"
 fill="url(#ouro)" stroke="#5f4819" stroke-width="3" style="filter:drop-shadow(0 7px 6px rgba(0,0,0,.55))"/>
<path d="M-24 -48 L-30 -72 L-13 -60 L0 -80 L13 -60 L30 -72 L24 -48 Z" fill="#173527"/>
<text x="0" y="24" text-anchor="middle" font-family="DejaVu Serif, serif" font-weight="bold" font-style="italic" font-size="50" fill="#173527" textLength="360" lengthAdjust="spacingAndGlyphs">Coroa Amp</text></g>"""

def chave(x, y):
    return f"""<circle cx="{x}" cy="{y}" r="17" fill="url(#ouro)"/><circle cx="{x}" cy="{y}" r="9" fill="#444"/>
<rect x="{x-6}" y="{y-34}" width="12" height="36" rx="6" fill="#d9d9d9" stroke="#777"/>"""

# ---------- cabecote 1200 x 520 ----------
head = f"""{DEFS}{alca(600, 4)}{corpo(20, 46, 1160, 446)}
{filete(ret(46, 72, 1108, 394, 22))}
<rect x="82" y="90" width="1036" height="170" rx="18" fill="url(#preto)"/>
{filete(ret(82, 90, 1036, 170, 18))}
<circle cx="126" cy="182" r="22" fill="url(#ouro)"/><circle cx="126" cy="182" r="10" fill="#050505"/>
<circle cx="1062" cy="142" r="15" fill="url(#ouro)"/><circle cx="1062" cy="142" r="9" fill="#ff6a3a" style="filter:drop-shadow(0 0 8px #ff6a3a)"/>
{chave(1062, 213)}
{placa(600, 377)}"""

# ---------- gabinete 900 x 820 ----------
tela = "M76 318 Q76 300 94 300 L352 300 Q450 236 548 300 L806 300 Q824 300 824 318 L824 728 Q824 746 806 746 L94 746 Q76 746 76 728 Z"
cab = f"""{DEFS}{alca(450, 2)}{corpo(20, 44, 860, 744)}
{filete(ret(46, 70, 808, 692, 22))}
<path d="{tela}" fill="url(#trama)"/><path d="{tela}" fill="url(#foco)"/>{filete(tela)}
{placa(450, 172, 0.95)}"""

# ---------- knob claro 256 x 256 (aponta para cima; gira pelo centro) ----------
knob = """<defs><radialGradient id="c" cx=".38" cy=".3" r=".85"><stop offset="0" stop-color="#fffaf0"/><stop offset=".6" stop-color="#e9dcb8"/><stop offset="1" stop-color="#a89668"/></radialGradient></defs>
<circle cx="128" cy="128" r="74" fill="url(#c)" stroke="#6e603f" stroke-width="4"/>
<path d="M128 6 Q146 10 152 44 L166 150 Q166 186 128 188 Q90 186 90 150 L104 44 Q110 10 128 6 Z" fill="url(#c)" stroke="#7d6d48" stroke-width="4"/>
<path d="M128 22 L128 112" stroke="#2a2416" stroke-width="9" stroke-linecap="round"/>"""

with sync_playwright() as p:
    b = p.chromium.launch()
    for nome, svg, w, h in (("amp", head, 1200, 520), ("cab", cab, 900, 820), ("knob_creme", knob, 256, 256)):
        pg = b.new_page(viewport={"width": w, "height": h})
        pg.set_content(f'<style>body{{margin:0;background:transparent}}</style><svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}">{svg}</svg>')
        pg.wait_for_timeout(300)
        pg.screenshot(path=str(OUT / f"{nome}.png"), omit_background=True)
        pg.close()
    b.close()
