# Joypad simgesi. 3 secenek uretir (araclar/simge-<harf>.png) ve secileni src/joypad.ico yapar.
# Kullanim: python araclar/simge-uret.py [A|B|C]
import os, sys
from PIL import Image, ImageDraw, ImageFilter, ImageChops
K = 4                      # super ornekleme
S = 256 * K
HERE = os.path.dirname(os.path.abspath(__file__))

def px(v): return int(v * K)

def kol_maskesi(detay=True):
    """Simetrik kol silueti (beyaz=kol) + delikler (siyah) ayri maske."""
    govde = Image.new('L', (S, S), 0)
    g = ImageDraw.Draw(govde)
    g.rounded_rectangle((px(42), px(74), px(214), px(146)), radius=px(34), fill=255)
    for yon in (-1, 1):                       # egik tutamaklar
        lay = Image.new('L', (S, S), 0)
        ImageDraw.Draw(lay).ellipse((px(128 - 31), px(96), px(128 + 31), px(186)), fill=255)
        lay = lay.rotate(yon * 22, resample=Image.BICUBIC, center=(px(128), px(96)))
        lay = ImageChops.offset(lay, yon * px(52), 0)
        govde = ImageChops.lighter(govde, lay)
    delik = Image.new('L', (S, S), 0)
    d = ImageDraw.Draw(delik)
    cx, cy, k, u = 86, 106, 6.5, 18       # D-pad
    d.rounded_rectangle((px(cx - k), px(cy - u), px(cx + k), px(cy + u)), radius=px(3), fill=255)
    d.rounded_rectangle((px(cx - u), px(cy - k), px(cx + u), px(cy + k)), radius=px(3), fill=255)
    bx, by, r, a = 170, 106, 7, 14         # ABXY
    for dx, dy in ((0, -a), (a, 0), (0, a), (-a, 0)):
        d.ellipse((px(bx + dx - r), px(by + dy - r), px(bx + dx + r), px(by + dy + r)), fill=255)
    if detay:   # cubuklar
        for sx in (110, 146):
            d.ellipse((px(sx - 10), px(122), px(sx + 10), px(142)), fill=255)
    return govde, delik

def zemin(renk1, renk2, kenar=None):
    im = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    grad = Image.new('RGBA', (1, S))
    for y in range(S):
        t = y / (S - 1)
        grad.putpixel((0, y), tuple(int(renk1[i] + (renk2[i] - renk1[i]) * t) for i in range(3)) + (255,))
    grad = grad.resize((S, S))
    m = Image.new('L', (S, S), 0)
    ImageDraw.Draw(m).rounded_rectangle((px(8), px(8), px(248), px(248)), radius=px(56), fill=255)
    im.paste(grad, (0, 0), m)
    if kenar:
        ImageDraw.Draw(im).rounded_rectangle((px(8), px(8), px(248), px(248)), radius=px(56), outline=kenar, width=px(3))
    return im

def boya(im, maske, renk):
    kat = Image.new('RGBA', (S, S), renk)
    im.paste(kat, (0, 0), maske)

def golge(im, maske):
    sh = maske.filter(ImageFilter.GaussianBlur(px(6)))
    sh = ImageChops.offset(sh, 0, px(5)).point(lambda v: v * 0.45)
    boya(im, sh, (0, 0, 0, 255))

def uret(secenek, detay=True):
    govde, delik = kol_maskesi(detay)
    kol = ImageChops.subtract(govde, delik)
    if secenek == 'A':      # koyu zemin, yesil kol
        im = zemin((40, 44, 54), (22, 24, 30), (60, 66, 80, 255))
        golge(im, govde); boya(im, kol, (34, 197, 94, 255))
    elif secenek == 'B':    # yesil zemin, beyaz kol
        im = zemin((52, 211, 113), (21, 150, 70))
        golge(im, govde); boya(im, kol, (248, 250, 252, 255))
    else:                   # koyu zemin, beyaz kol, renkli ABXY
        im = zemin((40, 44, 54), (22, 24, 30), (60, 66, 80, 255))
        golge(im, govde); boya(im, kol, (236, 239, 244, 255))
        d = ImageDraw.Draw(im)
        bx, by, r, a = 170, 106, 7, 14
        for (dx, dy), c in zip(((0, -a), (a, 0), (0, a), (-a, 0)),
                               ((250, 204, 21), (239, 68, 68), (34, 197, 94), (59, 130, 246))):
            d.ellipse((px(bx + dx - r), px(by + dy - r), px(bx + dx + r), px(by + dy + r)), fill=c + (255,))
    return im

def kucult(im, n): return im.resize((n, n), Image.LANCZOS)

if __name__ == '__main__':
    for h in 'ABC':
        kucult(uret(h), 256).save(os.path.join(HERE, f'simge-{h}.png'))
    # yan yana onizleme: 256 / 48 / 32 / 16
    sec = sys.argv[1] if len(sys.argv) > 1 else None
    on = Image.new('RGBA', (3 * 380, 300), (245, 246, 248, 255))
    for i, h in enumerate('ABC'):
        b = uret(h); bs = uret(h, detay=False)
        on.paste(kucult(b, 256), (i * 380 + 10, 20), kucult(b, 256))
        x = i * 380 + 280
        y = 30
        for n in (48, 32, 16):
            t = kucult(bs if n <= 32 else b, n); on.paste(t, (x, y), t); y += n + 16
        ImageDraw.Draw(on).text((i * 380 + 130, 282), h, fill=(0, 0, 0, 255))
    on.save(os.path.join(HERE, 'simge-secenekler.png'))
    if sec:
        boyut = [256, 128, 64, 48, 32, 24, 16]
        b = uret(sec); bs = uret(sec, detay=False)
        ims = [kucult(bs if n <= 32 else b, n) for n in boyut]
        ims[0].save(os.path.join(HERE, '..', 'src', 'joypad.ico'), sizes=[(n, n) for n in boyut], append_images=ims[1:])
        print('ico yazildi:', sec)
