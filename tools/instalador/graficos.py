"""Icono y graficos del instalador:  python tools/instalador/graficos.py   (mismo metodo que el de WAVIDI)"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter, ImageFont

INST = Path(__file__).resolve().parent
BG, PANEL, EDGE, TXT, DIM = (12, 14, 18), (28, 32, 41), (43, 49, 61), (230, 234, 241), (139, 148, 166)
AZUL, NARANJA, VERDE, VIOLETA = (63, 200, 255), (255, 154, 60), (123, 224, 138), (183, 155, 255)
NEGRITA = r"C:\Windows\Fonts\segoeuib.ttf"


def fondo(w, h):
    im = Image.new("RGB", (1, h))
    for y in range(h):
        t = y / max(1, h - 1)
        im.putpixel((0, y), tuple(round(a + (b - a) * t) for a, b in zip(PANEL, BG)))
    return im.resize((w, h)).convert("RGBA")


def simbolo(n):
    """Una voz, en blanco, y sus cuatro armonias: la misma frase a otras alturas."""
    im = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    for y, color in ((0.27, AZUL), (0.38, VERDE), (0.60, NARANJA), (0.71, VIOLETA), (0.49, TXT)):
        for x, largo, sube in ((0.19, 0.17, 0.0), (0.40, 0.13, -0.045), (0.57, 0.24, 0.02)):
            d.rounded_rectangle([n * x, n * (y + sube), n * (x + largo), n * (y + sube + 0.058)], radius=n * 0.022, fill=color + (255,))
    return im


def icono(n):
    g = 1024
    im = fondo(g, g)
    s = simbolo(g)
    s = s.resize((round(g * 1.12),) * 2, Image.LANCZOS).crop((round(g * .06), round(g * .06), round(g * .06) + g, round(g * .06) + g))
    im.alpha_composite(Image.blend(Image.new("RGBA", (g, g)), s.filter(ImageFilter.GaussianBlur(g * 0.02)), 0.5))
    im.alpha_composite(s)
    ImageDraw.Draw(im).rounded_rectangle([4, 4, g - 5, g - 5], radius=g * 0.18, outline=EDGE + (255,), width=12)
    m = Image.new("L", (g, g), 0)
    ImageDraw.Draw(m).rounded_rectangle([0, 0, g - 1, g - 1], radius=g * 0.18, fill=255)
    im.putalpha(m)
    return im.resize((n, n), Image.LANCZOS)


def lateral(e):
    w, h = 164 * 4, 314 * 4
    im = fondo(w, h)
    im.alpha_composite(simbolo(w), (0, round(h * 0.10)))
    d = ImageDraw.Draw(im)
    f = ImageFont.truetype(NEGRITA, 96)
    x = (w - d.textlength("VOCALCHIEF", font=f)) / 2
    d.text((x, h * 0.645), "VOCAL", font=f, fill=TXT, anchor="ls")
    d.text((x + d.textlength("VOCAL", font=f), h * 0.645), "CHIEF", font=f, fill=AZUL, anchor="ls")
    f2 = ImageFont.truetype(NEGRITA, 36)
    b = "B L A C K P A N D A"
    d.text(((w - d.textlength(b, font=f2)) / 2, h * 0.69), b, font=f2, fill=DIM)
    for i, color in enumerate((AZUL, VERDE, NARANJA, VIOLETA)):
        d.rectangle([i * w / 4, h - 14, (i + 1) * w / 4, h], fill=color)
    return im.resize((round(164 * e), round(314 * e)), Image.LANCZOS).convert("RGB")


INST.mkdir(exist_ok=True)
tam = [16, 20, 24, 32, 40, 48, 64, 128, 256]
caps = [icono(n) for n in tam]
caps[-1].save(INST / "vocalchief.ico", sizes=[(n, n) for n in tam], append_images=caps[:-1])
for p in (100, 125, 150, 175, 200):
    lateral(p / 100).save(INST / f"lateral_{p}.bmp")
    m = Image.new("RGBA", (round(.55 * p),) * 2, BG + (255,)); m.alpha_composite(icono(m.width)); m.convert("RGB").save(INST / f"mini_{p}.bmp")
