"""Dessine portraits des bots, jeux de pièces, plateaux, badges et icône.
usage: make_art.py assets   (Pillow requis)

Les jeux « bois », « metal », « neon », « pixel », « verre », « bonbon » et « encre » dérivent du jeu
classique (Green Chess, CC BY-SA 3.0) et restent sous cette licence. Le reste est dessiné ici."""
import math
import multiprocessing
import os
import random
import sys
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

ROOT = sys.argv[1]
OUT = ROOT + "/images"
KINDS = "pnbrqk"
SIZE = 200


def save(image, path, colors=None):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    if colors:
        image = image.quantize(colors)
    image.save(path, optimize=True)


def ramp(size, top, bottom):
    image = Image.new("RGB", (1, size[1]))
    for y in range(size[1]):
        k = y / max(1, size[1] - 1)
        image.putpixel((0, y), tuple(int(a + (b - a) * k) for a, b in zip(top, bottom)))
    return image.resize(size)


def stroke(mask, width):
    """Épaissit un masque."""
    for _ in range(width):
        mask = mask.filter(ImageFilter.MaxFilter(3))
    return mask


# --- Pièces -----------------------------------------------------------------
def classic(side, kind):
    return Image.open(f"{OUT}/pieces/classique/{side}{kind}.png").convert("RGBA").resize((SIZE, SIZE), Image.LANCZOS)


def split(image):
    """Sépare silhouette et traits : la luminosité dit où est le remplissage."""
    alpha = image.getchannel("A")
    light = image.convert("L")
    return alpha, light


def tinted(side, kind, line, top, bottom, texture=None, shine=0.0):
    image = classic(side, kind)
    alpha, light = split(image)
    if side == "b":  # traits clairs sur fond noir : on inverse les rôles
        light = ImageChops.invert(light)
    body = ramp((SIZE, SIZE), top, bottom)
    if texture is not None:
        body = Image.blend(body, texture, 0.45)
    if shine:
        gloss = Image.new("L", (SIZE, SIZE), 0)
        ImageDraw.Draw(gloss).ellipse([-SIZE * 0.25, -SIZE * 0.45, SIZE * 0.72, SIZE * 0.66], fill=int(255 * shine))
        body = Image.composite(Image.new("RGB", body.size, (255, 255, 255)), body, gloss.filter(ImageFilter.GaussianBlur(9)))
    result = Image.composite(body, Image.new("RGB", body.size, line), light)
    result = result.convert("RGBA")
    result.putalpha(alpha)
    return result


def grain(base, dark, seed, size=(SIZE, SIZE), scale=1.0):
    rng = random.Random(seed)
    phase, tilt = rng.random() * 9, rng.uniform(-0.05, 0.05)
    width, height = size
    image = Image.new("RGB", size)
    pixels = image.load()
    waves = [(rng.uniform(0.01, 0.03), rng.uniform(1, 4), rng.random() * 6) for _ in range(3)]
    for y in range(height):
        bend = sum(a * math.sin(y * f + p) for f, a, p in waves)
        for x in range(width):
            v = 0.5 + 0.5 * math.sin((x + y * tilt + bend * 2) * 0.16 / scale + phase + 1.7 * math.sin(x * 0.031 / scale + phase))
            v = 0.75 * v ** 2 + 0.25 * rng.random()
            pixels[x, y] = tuple(int(a + (b - a) * v) for a, b in zip(base, dark))
    return image


def glow(side, kind, color, core):
    image = classic(side, kind)
    alpha, light = split(image)
    if side == "b":
        light = ImageChops.invert(light)
    # Contour lumineux et corps presque noir.
    edge = ImageChops.subtract(alpha, light.point(lambda v: min(255, int(v * 1.25))))
    if side == "b":  # le jeu noir n'a pas de contour : on le tire de la silhouette
        inner = ImageChops.invert(stroke(ImageChops.invert(alpha), 3))
        edge = ImageChops.lighter(edge, ImageChops.subtract(alpha, inner))
    halo = stroke(edge, 1).filter(ImageFilter.GaussianBlur(6)).point(lambda v: min(255, int(v * 1.5)))
    result = Image.new("RGBA", (SIZE, SIZE), color + (0,))
    result.putalpha(halo)
    body = Image.new("RGBA", (SIZE, SIZE), core + (0,))
    body.putalpha(alpha.point(lambda v: int(v * 0.93)))
    result = Image.alpha_composite(result, body)
    line = Image.new("RGBA", (SIZE, SIZE), tuple(min(255, c + 70) for c in color) + (0,))
    line.putalpha(stroke(edge, 1))
    return Image.alpha_composite(result, line)


def pixelated(side, kind):
    small = classic(side, kind).resize((22, 22), Image.BOX)
    fill, line = ((250, 246, 230), (52, 44, 66)) if side == "w" else ((62, 54, 88), (18, 14, 30))
    out = Image.new("RGBA", (22, 22), (0, 0, 0, 0))
    solid = [[small.getpixel((x, y))[3] > 110 for x in range(22)] for y in range(22)]
    for y in range(22):
        for x in range(22):
            if not solid[y][x]:
                continue
            border = any(not (0 <= x + dx < 22 and 0 <= y + dy < 22) or not solid[y + dy][x + dx]
                         for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))
            r, g, b, _ = small.getpixel((x, y))
            detail = (r + g + b) / 3 < 105 if side == "w" else (r + g + b) / 3 > 120
            color = line if border else (tuple(int(c * 0.6) for c in fill) if side == "w" and detail
                                         else (196, 184, 236) if detail else fill)
            if not border and not detail and x > 11:
                color = tuple(int(c * 0.86) for c in color)
            out.putpixel((x, y), color + (255,))
    big = out.resize((198, 198), Image.NEAREST)
    canvas = Image.new("RGBA", (SIZE, SIZE), (0, 0, 0, 0))
    canvas.paste(big, (1, 1))
    return canvas


def shapes(draw, kind, s, color):
    """Silhouettes géométriques originales, dans un carré de côté 100 * s."""
    def r(x0, y0, x1, y1, radius=0):
        draw.rounded_rectangle([x0 * s, y0 * s, x1 * s, y1 * s], radius * s, fill=color)

    def c(x, y, q):
        draw.ellipse([(x - q) * s, (y - q) * s, (x + q) * s, (y + q) * s], fill=color)

    def p(*points):
        draw.polygon([(x * s, y * s) for x, y in points], fill=color)
    r(22, 80, 78, 91, 4)
    if kind == "p":
        c(50, 36, 14)
        r(37, 48, 63, 54, 3)
        p((43, 52), (57, 52), (68, 82), (32, 82))
    elif kind == "r":
        r(28, 22, 39, 42, 1)
        r(44.5, 22, 55.5, 42, 1)
        r(61, 22, 72, 42, 1)
        r(28, 32, 72, 45, 2)
        p((34, 44), (66, 44), (70, 82), (30, 82))
    elif kind == "b":
        c(50, 17, 6)
        p((50, 20), (68, 46), (61, 60), (39, 60), (32, 46))
        c(50, 47, 17)
        r(35, 60, 65, 66, 3)
        p((43, 64), (57, 64), (70, 82), (30, 82))
    elif kind == "q":
        for x, y in ((20, 32), (35, 21), (50, 16), (65, 21), (80, 32)):
            c(x, y, 5)
        p((20, 34), (34, 52), (35, 23), (46, 48), (50, 18), (54, 48), (65, 23), (66, 52), (80, 34), (70, 70), (30, 70))
        r(29, 66, 71, 73, 3)
        p((32, 72), (68, 72), (72, 82), (28, 82))
    elif kind == "k":
        r(46.5, 9, 53.5, 32, 1)
        r(39, 15, 61, 21.5, 1)
        c(36, 46, 16)
        c(64, 46, 16)
        p((36, 32), (50, 27), (64, 32), (74, 58), (68, 72), (32, 72), (26, 58))
        p((32, 70), (68, 70), (72, 82), (28, 82))
    else:
        p((40, 18), (47, 25), (60, 28), (71, 42), (74, 62), (73, 82), (32, 82), (36, 68), (48, 56), (47, 51),
          (36, 55), (29, 62), (22, 57), (21, 49), (32, 36), (35, 27))
        c(27, 56, 6)


def flat(kind, fill, line, width, accent=None):
    big = 8
    mask = Image.new("L", (100 * big, 100 * big), 0)
    shapes(ImageDraw.Draw(mask), kind, big, 255)
    mask = mask.resize((SIZE, SIZE), Image.LANCZOS)
    outer = stroke(mask, width)
    result = Image.new("RGBA", (SIZE, SIZE), line + (0,))
    result.putalpha(outer)
    body = Image.new("RGBA", (SIZE, SIZE), fill + (0,))
    body.putalpha(mask)
    result = Image.alpha_composite(result, body)
    if accent:  # ombre portée franche sur la moitié droite
        half = Image.new("L", (SIZE, SIZE), 0)
        ImageDraw.Draw(half).rectangle([SIZE // 2, 0, SIZE, SIZE], fill=255)
        shade = Image.new("RGBA", (SIZE, SIZE), accent + (0,))
        shade.putalpha(ImageChops.multiply(mask, half))
        result = Image.alpha_composite(result, shade)
    draw = ImageDraw.Draw(result)
    if kind == "n":
        draw.ellipse([78, 74, 88, 84], fill=line + (255,))
    if kind == "b":
        draw.line([(100, 72), (100, 108)], fill=line + (255,), width=6)
        draw.line([(84, 88), (116, 88)], fill=line + (255,), width=6)
    return result


def token(kind, side):
    big = 4
    n = SIZE * big
    disc = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    draw = ImageDraw.Draw(disc)
    rim, face, ink = ((206, 176, 120), (250, 240, 218), (74, 48, 28)) if side == "w" else ((22, 24, 30), (66, 72, 86), (244, 236, 214))
    draw.ellipse([n * 0.07, n * 0.09, n * 0.93, n * 0.95], fill=(0, 0, 0, 90))
    draw.ellipse([n * 0.07, n * 0.06, n * 0.93, n * 0.92], fill=rim + (255,))
    draw.ellipse([n * 0.115, n * 0.105, n * 0.885, n * 0.875], fill=face + (255,))
    draw.ellipse([n * 0.15, n * 0.14, n * 0.85, n * 0.84], outline=rim + (255,), width=big * 2)
    glyph = Image.new("L", (100 * big, 100 * big), 0)
    shapes(ImageDraw.Draw(glyph), kind, big, 255)
    glyph = glyph.resize((int(n * 0.58), int(n * 0.58)), Image.LANCZOS)
    disc.paste(Image.new("RGBA", glyph.size, ink + (255,)), (int(n * 0.21), int(n * 0.19)), glyph)
    return disc.resize((SIZE, SIZE), Image.LANCZOS)


def pieces():
    woods = {"w": grain((236, 204, 152), (198, 150, 92), 4), "b": grain((112, 66, 40), (62, 32, 20), 9)}
    for side in "wb":
        for kind in KINDS:
            w = side == "w"
            sets = {
                "bois": tinted(side, kind, (70, 40, 20) if w else (226, 186, 136), (246, 218, 170) if w else (124, 74, 46),
                               (206, 160, 104) if w else (66, 36, 24), woods[side], 0.16),
                "metal": tinted(side, kind, (92, 66, 16) if w else (206, 214, 226), (255, 240, 178) if w else (104, 114, 130),
                                (204, 150, 46) if w else (34, 40, 52), None, 0.42 if w else 0.2),
                "neon": glow(side, kind, (40, 226, 255) if w else (255, 54, 168), (10, 34, 46) if w else (44, 8, 36)),
                "verre": tinted(side, kind, (90, 140, 176) if w else (150, 196, 226), (252, 254, 255) if w else (44, 74, 108),
                                (186, 218, 238) if w else (12, 24, 46), None, 0.5 if w else 0.22),
                "bonbon": tinted(side, kind, (168, 84, 124) if w else (255, 226, 240), (255, 246, 250) if w else (150, 92, 196),
                                 (255, 192, 216) if w else (92, 48, 150), None, 0.34),
                "encre": tinted(side, kind, (34, 40, 84) if w else (232, 236, 250), (250, 248, 240) if w else (52, 64, 132),
                                (238, 234, 222) if w else (32, 40, 92)),
                "pixel": pixelated(side, kind),
                "minimal": flat(kind, (252, 252, 250) if w else (46, 50, 58), (46, 50, 58) if w else (226, 230, 236), 4 if w else 3,
                                (226, 229, 232) if w else (30, 33, 40)),
                "jetons": token(kind, side),
            }
            for name, image in sets.items():
                save(image, f"{OUT}/pieces/{name}/{side}{kind}.png", None if name in ("neon", "verre") else 128)


# --- Plateaux texturés --------------------------------------------------------
def marble(base, vein, seed, size):
    rng = random.Random(seed)
    image = Image.new("RGB", (size, size), base)
    layer = Image.new("L", (size, size), 0)
    draw = ImageDraw.Draw(layer)
    for _ in range(5):
        x, y, a = rng.uniform(0, size), rng.uniform(0, size), rng.uniform(0, 6.3)
        points = []
        for _ in range(46):
            points.append((x, y))
            a += rng.uniform(-0.5, 0.5)
            x += math.cos(a) * size / 22
            y += math.sin(a) * size / 22
        draw.line(points, fill=rng.randint(70, 190), width=rng.choice((1, 2, 3)))
    layer = ImageChops.lighter(layer.filter(ImageFilter.GaussianBlur(1.2)), layer.filter(ImageFilter.GaussianBlur(9)))
    return Image.composite(Image.new("RGB", image.size, vein), image, layer)


def board(name, cell):
    side = 100
    image = Image.new("RGB", (800, 800))
    for i in range(64):
        x, y = i % 8, i // 8
        image.paste(cell((x + y) % 2 == 0, i).resize((side, side)), (x * side, y * side))
    save(image, f"{OUT}/boards/{name}.png", 160)


def felt(light, i):
    rng = random.Random(i)
    base = (214, 224, 196) if light else (52, 108, 78)
    noise = Image.effect_noise((100, 100), 26).convert("L")
    tint = Image.merge("RGB", [noise.point(lambda v, b=b: max(0, min(255, b + (v - 128) // 4))) for b in base])
    return tint.rotate(rng.choice((0, 90, 180, 270)))


def steel(light, i):
    base = (190, 198, 208) if light else (88, 98, 112)
    noise = Image.effect_noise((100, 100), 40).convert("L").resize((800, 100)).crop((0, 0, 100, 100)).filter(ImageFilter.GaussianBlur(0.6))
    image = Image.merge("RGB", [noise.point(lambda v, b=b: max(0, min(255, b + (v - 128) // 6))) for b in base])
    shine = ramp((100, 100), tuple(min(255, c + 22) for c in base), tuple(c - 18 for c in base))
    return Image.blend(image, shine, 0.5)


def night(light, i):
    rng = random.Random(i * 31)
    image = ramp((100, 100), *(((86, 96, 156), (66, 72, 128)) if light else ((34, 34, 76), (22, 20, 54))))
    draw = ImageDraw.Draw(image)
    for _ in range(5 if light else 9):
        x, y, q = rng.randint(3, 96), rng.randint(3, 96), rng.choice((0.5, 0.5, 1))
        draw.ellipse([x - q, y - q, x + q, y + q], fill=(214, 220, 255) if not light else (150, 160, 220))
    return image


def boards():
    board("bois", lambda light, i: grain((228, 190, 138), (204, 160, 106), i, (100, 100), 1.6) if light
          else grain((150, 96, 60), (112, 66, 40), i, (100, 100), 1.6))
    board("marbre", lambda light, i: marble((238, 238, 234), (176, 178, 184), i, 100) if light
          else marble((92, 112, 106), (164, 184, 174), i, 100))
    board("feutre", felt)
    board("acier", steel)
    board("nuit", night)


# --- Badges du bilan ------------------------------------------------------------
def badges():
    path_badges()
    n = 384
    font = ImageFont.truetype(ROOT + "/fonts/Barlow-SemiBold.ttf", 300)
    colors = {"brillant": (38, 190, 176), "tres-bon": (84, 140, 204), "meilleur": (118, 176, 72), "excellent": (136, 186, 92),
              "bon": (122, 158, 112), "theorie": (176, 136, 100), "imprecision": (240, 190, 64), "erreur": (238, 146, 66),
              "manque": (238, 108, 92), "gaffe": (222, 66, 62), "force": (140, 150, 160)}
    texts = {"brillant": "!!", "tres-bon": "!", "imprecision": "?!", "erreur": "?", "gaffe": "??"}
    white = (255, 255, 255, 255)
    for name, color in colors.items():
        image = Image.new("RGBA", (n, n), (0, 0, 0, 0))
        draw = ImageDraw.Draw(image)
        draw.ellipse([8, 16, n - 8, n], fill=(0, 0, 0, 70))
        draw.ellipse([8, 6, n - 8, n - 10], fill=color + (255,))
        c = n / 2 - 2
        if name in texts:
            draw.text((n / 2, c), texts[name], font=font, fill=white, anchor="mm")
        elif name == "meilleur":
            points = []
            for k in range(10):
                q, a = (128 if k % 2 == 0 else 54), -math.pi / 2 + k * math.pi / 5
                points.append((n / 2 + q * math.cos(a), c + 6 + q * math.sin(a)))
            draw.polygon(points, fill=white)
        elif name in ("bon", "excellent"):
            for shift in ((0,) if name == "bon" else (-42, 48)):
                draw.line([(n / 2 - 84 + shift, c + 6), (n / 2 - 22 + shift, c + 70), (n / 2 + 92 + shift, c - 66)],
                          fill=white, width=42 if name == "bon" else 32, joint="curve")
        elif name == "theorie":
            draw.polygon([(76, 116), (184, 140), (184, 286), (76, 262)], fill=white)
            draw.polygon([(n - 76, 116), (n - 184, 140), (n - 184, 286), (n - 76, 262)], fill=white)
        elif name == "manque":
            for d in (-1, 1):
                draw.line([(n / 2 - 74, c - 74 * d), (n / 2 + 74, c + 74 * d)], fill=white, width=46)
        else:
            draw.rectangle([92, c - 22, 210, c + 22], fill=white)
            draw.polygon([(196, c - 80), (300, c), (196, c + 80)], fill=white)
        save(image.resize((96, 96), Image.LANCZOS), f"{OUT}/badges/{name}.png")


def path_badges():
    """Étoiles et cadenas du parcours de problèmes."""
    n = 384
    for name, outer, inner in (("etoile", (206, 138, 20), (255, 208, 72)), ("etoile-vide", (112, 122, 134), (70, 78, 90))):
        image = Image.new("RGBA", (n, n), (0, 0, 0, 0))
        draw = ImageDraw.Draw(image)
        for size, color in ((184, outer), (150, inner)):
            points = []
            for k in range(10):
                q, a = (size if k % 2 == 0 else size * 0.5), -math.pi / 2 + k * math.pi / 5
                points.append((n / 2 + q * math.cos(a), n / 2 + 14 + q * math.sin(a)))
            draw.polygon(points, fill=color + (255,))
            draw.line(points + points[:2], fill=color + (255,), width=18, joint="curve")
        save(image.resize((64, 64), Image.LANCZOS), f"{OUT}/badges/{name}.png")
    image = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    draw = ImageDraw.Draw(image)
    draw.arc([112, 40, 272, 250], 180, 360, fill=(176, 184, 194, 255), width=38)
    draw.rectangle([112, 140, 149, 190], fill=(176, 184, 194, 255))
    draw.rectangle([235, 140, 272, 190], fill=(176, 184, 194, 255))
    draw.rounded_rectangle([72, 170, 312, 344], 34, fill=(206, 212, 220, 255))
    draw.ellipse([168, 214, 216, 262], fill=(70, 78, 90, 255))
    draw.rectangle([182, 240, 202, 300], fill=(70, 78, 90, 255))
    save(image.resize((64, 64), Image.LANCZOS), f"{OUT}/badges/cadenas.png")


# --- Portraits : des pièces vivantes ----------------------------------------------
def bot(kind, color, back, iris, mood, *extras):
    return dict(kind=kind, color=color, back=back, iris=iris, mood=mood, extras=extras)


BOTS = {
    "leo": bot("p", (255, 138, 62), (255, 210, 104), (70, 130, 210), "rire", "meches", "taches"),
    "mina": bot("q", (250, 128, 176), (255, 206, 222), (150, 84, 190), "sourire", "cils", "noeud"),
    "gaspard": bot("p", (112, 190, 88), (206, 234, 160), (80, 110, 60), "gourmand", "bavoir"),
    "zoe": bot("p", (46, 184, 196), (172, 232, 232), (120, 78, 40), "rire", "bandeau", "cils"),
    "basile": bot("r", (126, 158, 206), (204, 220, 242), (70, 100, 150), "calme", "lunettes", "echarpe"),
    "nora": bot("b", (96, 178, 98), (204, 234, 164), (90, 130, 50), "malin", "chapeau", "cils"),
    "hugo": bot("r", (214, 160, 100), (246, 222, 184), (100, 66, 40), "sourire", "moustache"),
    "ines": bot("n", (164, 104, 226), (222, 198, 250), (110, 60, 170), "malin", "criniere-rose", "cils"),
    "malik": bot("p", (226, 88, 56), (255, 196, 150), (90, 50, 36), "malin", "ninja"),
    "clara": bot("b", (72, 190, 160), (190, 238, 222), (40, 120, 120), "calme", "lunettes-rouges", "cils"),
    "sacha": bot("q", (222, 54, 66), (255, 172, 160), (150, 40, 40), "feroce", "cicatrice"),
    "yuki": bot("n", (150, 206, 248), (218, 238, 255), (60, 100, 170), "calme", "criniere-bleue", "fleur", "cils"),
    "viktor": bot("r", (134, 146, 168), (196, 208, 226), (70, 110, 160), "severe", "moustache-blanche"),
    "elena": bot("k", (190, 132, 214), (234, 208, 244), (80, 140, 90), "sourire", "cils", "boucles"),
    "raphael": bot("n", (64, 128, 226), (176, 208, 255), (50, 70, 130), "malin", "criniere-sombre", "lunettes"),
    "ada": bot("q", (92, 84, 206), (196, 192, 250), (60, 50, 140), "calme", "cils", "boucles", "diademe"),
    "magnar": bot("k", (74, 92, 120), (164, 182, 206), (80, 170, 220), "severe", "barbe", "cape"),
    "caissa": bot("q", (255, 204, 84), (58, 58, 130), (130, 90, 220), "sourire", "cils", "laurier", "etoiles"),
}


def curve(points, steps=12):
    """Courbe fermée passant par tous les points (Catmull-Rom)."""
    out, n = [], len(points)
    for i in range(n):
        p0, p1, p2, p3 = (points[(i + j - 1) % n] for j in range(4))
        for j in range(steps):
            t = j / steps
            out.append(tuple(0.5 * (2 * p1[c] + (p2[c] - p0[c]) * t + (2 * p0[c] - 5 * p1[c] + 4 * p2[c] - p3[c]) * t * t
                             + (3 * p1[c] - p0[c] - 3 * p2[c] + p3[c]) * t ** 3) for c in (0, 1)))
    return out


def symmetric(right):
    """Contour fermé à partir de sa moitié droite, de haut en bas."""
    return right + [(256 - x, y) for x, y in reversed(right) if x != 128]


def oval(x, y, a, b=None, turn=0):
    b, r = b or a, math.radians(turn)
    angles = [i * math.pi / 36 for i in range(72)]
    return [(x + a * math.cos(t) * math.cos(r) - b * math.sin(t) * math.sin(r),
             y + a * math.cos(t) * math.sin(r) + b * math.sin(t) * math.cos(r)) for t in angles]


def bend(x0, y0, x1, y1, sag, steps=20):
    return [(x0 + (x1 - x0) * t / steps, y0 + (y1 - y0) * t / steps + sag * 4 * (t / steps) * (1 - t / steps)) for t in range(steps + 1)]


def up(c, f):
    return tuple(max(0, min(255, int(v + (255 - v) * f) if f > 0 else int(v * (1 + f)))) for v in c)


def portrait(name):
    spec = BOTS[name]
    k = 4
    n = 256 * k
    color, extras, mood = spec["color"], spec["extras"], spec["mood"]
    deep, ink = up(color, -0.66), (44, 32, 44)
    image = ramp((n, n), up(spec["back"], 0.12), up(spec["back"], -0.14))

    def mask_of(points):
        mask = Image.new("L", (n, n), 0)
        ImageDraw.Draw(mask).polygon([(x * k, y * k) for x, y in points], fill=255)
        return mask

    def fill(shape, tint, inside=None, blur=0, strength=1.0):
        mask = shape if isinstance(shape, Image.Image) else mask_of(shape)
        if blur:
            mask = mask.filter(ImageFilter.GaussianBlur(blur * k))
        if inside is not None:
            mask = ImageChops.multiply(mask, inside)
        if strength < 1:
            mask = mask.point(lambda v: int(v * strength))
        image.paste(tint, (0, 0, n, n), mask)
        return mask

    def stroke_line(points, tint, width):
        d = ImageDraw.Draw(image)
        scaled = [(x * k, y * k) for x, y in points]
        d.line(scaled, fill=tint, width=int(width * k), joint="curve")
        q = width * k / 2 - 0.5
        for x, y in (scaled[0], scaled[-1]):
            d.ellipse([x - q, y - q, x + q, y + q], fill=tint)

    body = Image.new("L", (n, n), 0)  # ce qui est déjà dessiné : les ombres ne tombent que dessus

    def solid(shape, tint, gloss=True, line=2.4):
        """Volume laqué sans contour : ombre douce sur ce qui est derrière, dégradé, ombre à droite, reflet à gauche."""
        mask = shape if isinstance(shape, Image.Image) else mask_of(shape)
        cast = ImageChops.multiply(ImageChops.offset(mask, 0, int(line * k)), body)
        fill(cast, up(tint, -0.7), None, line * 1.3, 0.42)
        body.paste(255, (0, 0), mask)
        box = mask.getbbox()
        shade = Image.new("RGB", (n, n), tint)
        shade.paste(ramp((n, box[3] - box[1]), up(tint, 0.26), up(tint, -0.16)), (0, box[1]))
        image.paste(shade, (0, 0), mask)
        q = min(1.0, min(box[2] - box[0], box[3] - box[1]) / k / 80)  # les petites pièces gardent leur éclat
        side = ImageChops.offset(mask, int(-9 * k * q), int(-4 * k * q)).filter(ImageFilter.GaussianBlur(7 * k * q))
        fill(ImageChops.invert(side), up(tint, -0.46), mask, 0, 0.55)
        if gloss:
            x0, y0, x1, y1 = (v / k for v in box)
            fill(oval(x0 + (x1 - x0) * 0.24, y0 + (y1 - y0) * 0.25, (x1 - x0) * 0.09, (y1 - y0) * 0.14, 24), (255, 255, 255), mask, 2.2, 0.75)
        return mask

    # Décor : lueur très diffuse (aucun bord visible), étoiles, ombre au sol.
    fill(oval(128, 112, 74), up(spec["back"], 0.4 if name != "caissa" else 0.2), None, 34, 0.8)
    if "etoiles" in extras:
        rng = random.Random(8)
        for _ in range(40):
            fill(oval(rng.randint(6, 250), rng.randint(6, 220), rng.choice((0.8, 1.2, 2))), (255, 242, 200))
    fill(oval(128, 240, 88, 13), up(spec["back"], -0.6), None, 5, 0.7)
    if "cape" in extras:
        solid(curve([(76, 150), (180, 150), (222, 236), (128, 246), (34, 236)]), (176, 44, 54), False)

    # Socle commun, puis la tête propre à chaque pièce. Vu légèrement de dessus, tout anneau
    # est un boudin dont la face avant descend : même courbure partout, bouts ronds.
    kind = spec["kind"]

    def ring(half, y, sag, radius, tint):
        path = bend(128 - half, y, 128 + half, y, sag, 60)
        mask = Image.new("L", (n, n), 0)
        d = ImageDraw.Draw(mask)
        for px, py in path:
            d.ellipse([(px - radius) * k, (py - radius) * k, (px + radius) * k, (py + radius) * k], fill=255)
        solid(mask, tint, False)
        low = ImageChops.subtract(mask, ImageChops.offset(mask, 0, int(-radius * 0.75 * k)))
        fill(low, up(tint, -0.5), mask, radius * 0.3, 0.6)  # dessous du boudin
        top = [(px, py - radius * 0.42) for px, py in path[6:40]]
        light = Image.new("L", (n, n), 0)
        ImageDraw.Draw(light).line([(px * k, py * k) for px, py in top], fill=255, width=int(radius * 0.42 * k), joint="curve")
        fill(light, up(tint, 0.75), mask, radius * 0.16, 0.7)

    ring(56, 220, 9, 15, color)
    flare = [(102, 150), (101, 168), (95, 184), (84, 197), (70, 207)]
    solid(flare + bend(70, 207, 186, 207, 11) + [(256 - x, y) for x, y in reversed(flare)], color, False)
    fill(curve([(108, 176), (112, 178), (100, 200), (90, 207), (88, 204)]), (255, 255, 255), body, 2.4, 0.5)
    collar = {"p": 160, "b": 162, "r": 163, "n": 170, "q": 166, "k": 165}[kind]
    ring(36, collar, 9, 8.5, up(color, 0.1))
    eye_y, gap = 104, 27.5
    if kind == "p":
        head = solid(oval(128, 98, 66, 64), color)
        eye_y = 104
    elif kind == "b":
        solid(oval(128, 22, 11), up(color, 0.2))
        head = solid(curve(symmetric([(128, 28), (146, 42), (178, 82), (184, 122), (164, 156), (128, 164)])), color)
        if "chapeau" not in extras:
            stroke_line([(148, 48), (164, 74)], deep, 7)
        eye_y = 118
    elif kind == "r":
        head = solid(symmetric([(128, 34), (142, 34), (142, 50), (160, 50), (160, 30), (190, 30), (192, 72), (180, 84), (182, 150), (172, 162), (128, 164)]), color)
        fill([(66, 76), (190, 76), (180, 85), (76, 85)], up(color, -0.36), head, 1, 0.8)
        eye_y = 114
    elif kind == "n":
        mane = {"criniere-rose": (255, 122, 170), "criniere-bleue": (70, 104, 190), "criniere-sombre": (40, 46, 84)}[extras[0] if extras[0].startswith("crin") else "criniere-sombre"]
        for x, y, q in ((66, 150, 20), (60, 122, 21), (62, 92, 22), (74, 64, 22), (190, 150, 20), (196, 122, 21), (194, 92, 22), (182, 64, 22)):
            solid(oval(x, y, q), mane, False, 1.8)
        for side in (0, 1):
            ear = [(82, 74), (74, 26), (92, 24), (112, 58)]
            inner = [(88, 64), (82, 38), (90, 36), (102, 58)]
            flip = (lambda p: [(256 - x, y) for x, y in p]) if side else (lambda p: p)
            solid(curve(flip(ear)), color, False)
            fill(curve(flip(inner)), up(color, -0.36))
        head = solid(curve(symmetric([(128, 46), (164, 56), (182, 92), (174, 126), (170, 150), (150, 172), (128, 175)])), color)
        fill(curve(symmetric([(128, 128), (158, 134), (168, 152), (150, 170), (128, 173)])), up(color, 0.55), head, 1.2, 0.85)
        for x in (112, 144):
            fill(oval(x, 142, 4, 5.4, 14 if x < 128 else -14), up(color, -0.5))
        for x, y, q in ((112, 44, 17), (130, 38, 19), (148, 46, 16)):
            solid(oval(x, y, q), mane, False, 1.8)
        eye_y = 103
    elif kind == "q":
        tips = [(48, 52), (86, 28), (128, 18), (170, 28), (208, 52)]
        head = solid([(74, 164), (48, 58), (80, 92), (86, 36), (110, 82), (128, 26), (146, 82), (170, 36), (176, 92), (208, 58), (182, 164), (128, 172)], color)
        jewel = {"mina": (255, 236, 120), "sacha": (60, 40, 52), "ada": (255, 206, 92), "caissa": (255, 244, 214)}[name]
        for x, y in tips:
            solid(oval(x, y, 11), jewel)
        eye_y = 120
    else:
        cross = (255, 214, 104)
        solid([(121, 6), (135, 6), (135, 18), (147, 18), (147, 31), (135, 31), (135, 50), (121, 50), (121, 31), (109, 31), (109, 18), (121, 18)], cross, False, 1.8)
        head = solid(curve(symmetric([(128, 46), (160, 38), (192, 54), (198, 88), (184, 130), (172, 160), (128, 168)])), color)
        solid(bend(63, 58, 193, 58, 13) + bend(194, 71, 62, 71, 13), cross, False, 1.6)
        for x, y in ((94, 74), (128, 78), (162, 74)):
            solid(oval(x, y, 5), (232, 80, 96), False, 1)
        eye_y = 121

    # Visage.
    y = eye_y
    for s in (-1, 1):
        x = 128 + gap * s
        if mood == "gourmand":
            stroke_line(bend(x - 13, y + 4, x + 13, y + 4, -13), ink, 5)
        else:
            fill(oval(x, y + 1, 20, 22), up(color, -0.42), head, 1.2, 0.8)
            white = fill(oval(x, y, 18, 20), (255, 255, 255))
            gaze = x - 2 * s
            fill(oval(gaze, y + 1.5, 13.4, 14.6), up(spec["iris"], -0.4), white)
            fill(oval(gaze, y + 2, 11.8, 13), spec["iris"], white)
            fill(oval(gaze, y + 8, 8, 6), up(spec["iris"], 0.5), white, 1)
            fill(oval(gaze, y + 1.5, 7.4, 8.4), (22, 16, 26), white)
            fill(oval(x, y - 19, 20, 8), (70, 60, 100), white, 2, 0.4)
            fill(oval(gaze - 4.6, y - 5, 4.8, 5.2), (255, 255, 255))
            fill(oval(gaze + 5, y + 7, 2.2), (255, 255, 255))
            drop = {"malin": (9, 3), "severe": (11, 7), "feroce": (11, 9), "calme": (9, 0)}.get(mood)
            if drop:  # paupière : c'est elle qui donne le caractère
                low, tilt = drop
                lid = [(x - 23, y - 26), (x + 23, y - 26), (x + 23, y - 22 + low - tilt * s), (x - 23, y - 22 + low + tilt * s)]
                eyeball = mask_of(oval(x, y, 20.5, 22.5))
                fill(lid, up(color, 0.06), eyeball)
                edge = mask_of(lid)
                stroke = ImageChops.multiply(ImageChops.subtract(ImageChops.offset(edge, 0, 3 * k), edge), eyeball)
                fill(stroke, deep)
            if "cils" in extras:
                for ax, ay, bx, by in ((18, -8, 26, -14), (14, -15, 20.5, -23)):
                    stroke_line([(x + ax * s, y + ay), (x + bx * s, y + by)], deep, 3.4)
        inner, outer = {"severe": (7, -4), "feroce": (8, -5), "malin": (3, -6 if s > 0 else 1)}.get(mood, (-1, 0))
        brow = {"viktor": (244, 246, 250), "magnar": (240, 206, 128), "hugo": (110, 66, 38)}.get(name, deep)
        if not {"chapeau", "bandeau", "ninja", "laurier"} & set(extras) and kind != "k" or name == "magnar":
            stroke_line(bend(x - 13 * s, y - 29 + inner, x + 14 * s, y - 29 + outer, -4), brow, 8 if name in ("viktor", "magnar", "hugo") else 5)
        fill(oval(128 + 48 * s, y + 27, 8.5, 5.4), (255, 96, 110), head, 2.4, 0.6)
    m = y + (27 if kind != "n" else 52)
    if {"moustache", "moustache-blanche"} & set(extras):
        pass  # la moustache cache la bouche
    elif mood == "rire":
        mouth = fill(bend(107, m, 149, m, 2) + bend(149, m, 107, m, 25), ink)
        mouth = fill(bend(110, m + 2, 146, m + 2, 2) + bend(146, m + 2, 110, m + 2, 20), (150, 36, 56))
        fill(oval(128, m + 16, 11, 7), (250, 118, 128), mouth)
        fill(bend(110, m, 146, m, 2) + bend(146, m + 6, 110, m + 6, 2), (255, 255, 255), mouth)
    elif mood == "gourmand":
        stroke_line(bend(106, m, 150, m, 14), ink, 4.6)
        fill(curve([(132, m + 7), (148, m + 4), (149, m + 15), (141, m + 20), (133, m + 15)]), ink)
        fill(curve([(134, m + 8), (146, m + 6), (147, m + 14), (141, m + 17), (135, m + 14)]), (250, 118, 128))
    elif mood == "sourire":
        stroke_line(bend(112, m + 1, 144, m + 1, 11), ink, 4.6)
    elif mood == "malin":
        stroke_line(bend(113, m + 4, 145, m - 2, 7), ink, 4.6)
    elif mood == "calme":
        stroke_line(bend(117, m + 3, 139, m + 3, 5), ink, 4.4)
    elif mood == "feroce":
        stroke_line(bend(110, m + 6, 146, m + 1, 5), ink, 5)
        fill([(134, m + 4), (143, m + 3), (139, m + 13)], (255, 255, 255))
    else:
        stroke_line(bend(115, m + 7, 141, m + 7, -6), ink, 4.6)

    # Accessoires.
    if "taches" in extras:
        for x, q in ((76, 3), (83, 9), (90, 5), (166, 5), (173, 9), (180, 3)):
            fill(oval(x, y + 22 + q, 2.2), up(color, -0.4))
    if "meches" in extras:
        solid([(82, 58), (72, 28), (96, 40), (104, 10), (124, 34), (146, 6), (150, 36), (180, 24), (172, 56), (150, 48), (128, 54), (106, 48)], (196, 74, 30), False)
    if "noeud" in extras:
        for s in (-1, 1):
            solid(curve([(128, 176), (128 + 34 * s, 158), (128 + 38 * s, 192)], 8), (255, 92, 130), False, 1.8)
        solid(oval(128, 177, 9), (255, 128, 160), False, 1.8)
    if "bavoir" in extras:
        bib = solid(curve([(88, 166), (128, 174), (168, 166), (170, 200), (128, 226), (86, 200)]), (252, 252, 252), False, 1.8)
        for x, z in ((104, 186), (128, 194), (152, 186), (116, 208), (140, 208)):
            fill(oval(x, z, 4), (232, 76, 76), bib)
        stroke_line([(219, 150), (223, 230)], (150, 160, 174), 6)  # fourchette, il a toujours faim
        for q in (-9, 0, 9):
            stroke_line([(219 + q, 152), (218 + q, 124)], (190, 200, 212), 4.4)
        stroke_line(bend(210, 152, 228, 152, 7), (190, 200, 212), 5)
    if "bandeau" in extras or "ninja" in extras:
        tint = (255, 212, 74) if "bandeau" in extras else (44, 42, 58)
        if "ninja" in extras:
            for dy in (0, 16):
                solid(curve([(180, 58), (222, 46 + dy), (234, 64 + dy), (184, 70)]), tint, False, 1.8)
        band = mask_of(bend(58, 68, 198, 68, -18) + bend(198, 50, 58, 50, -18))
        solid(ImageChops.multiply(band, head), tint, False, 1.4)
        if "ninja" in extras:
            solid(oval(128, 50, 9), (240, 196, 80), False, 1.4)
    if "lunettes" in extras or "lunettes-rouges" in extras:
        frame = (222, 48, 84) if "lunettes-rouges" in extras else (52, 44, 60) if name == "raphael" else (150, 92, 48)
        for s in (-1, 1):
            x = 128 + gap * s
            lens = mask_of(oval(x, y, 23, 24.5))
            for q in (-9, 2):
                fill([(x + q, y - 28), (x + q + 6, y - 28), (x + q - 12, y + 28), (x + q - 18, y + 28)], (255, 255, 255), lens, 0.8, 0.28)
            stroke_line(oval(x, y, 23, 24.5) + [(x + 23, y)], up(frame, -0.45), 6)
            stroke_line(oval(x, y, 23, 24.5) + [(x + 23, y)], frame, 4)
            stroke_line(oval(x - 0.6, y - 0.6, 23, 24.5)[38:50], up(frame, 0.6), 1.8)
    if "echarpe" in extras:
        solid(curve([(150, 176), (176, 170), (186, 224), (158, 230)]), (206, 58, 58), False, 1.8)
        for z in (200, 212):
            stroke_line([(160, z + 2), (180, z - 2)], (255, 226, 190), 4)
        solid(curve([(74, 162), (128, 172), (182, 162), (186, 180), (128, 194), (70, 180)]), (228, 72, 66), False, 1.8)
    if "chapeau" in extras:
        straw = (244, 208, 124)
        solid(oval(128, 70, 88, 15), straw, False)
        crown = solid(curve(symmetric([(128, 6), (158, 11), (170, 36), (174, 68), (128, 77)])), straw)
        fill(bend(76, 52, 180, 52, 9) + bend(181, 67, 75, 67, 9), (206, 78, 62), crown)
        for i in range(5):
            a = i * math.pi * 2 / 5
            fill(oval(164 + 7 * math.cos(a), 62 + 7 * math.sin(a), 5.4), (255, 255, 255))
        fill(oval(164, 62, 4.4), (255, 200, 60))
    if {"moustache", "moustache-blanche", "barbe"} & set(extras):
        hair = {"hugo": (122, 74, 42), "viktor": (240, 243, 248), "magnar": (240, 204, 120)}[name]
        if "barbe" in extras:
            solid(curve([(80, y + 26), (104, y + 29), (128, y + 26), (152, y + 29), (176, y + 26), (170, y + 58), (148, y + 76), (128, y + 100), (108, y + 76), (86, y + 58)]), hair, False, 2)
            for x in (108, 128, 148):
                stroke_line(bend(x, y + 50, 128 + (x - 128) * 0.7, y + 76, 0), up(hair, -0.26), 2.6)
            fill(oval(128, y + 46, 12, 4.6), (120, 44, 50))
        for s in (-1, 1):
            solid(curve([(128, y + 27), (128 + 18 * s, y + 26), (128 + 36 * s, y + 31), (128 + 48 * s, y + 26), (128 + 41 * s, y + 41), (128 + 19 * s, y + 41), (128, y + 36)]), hair, False, 1.8)
    if "boucles" in extras:
        for s in (-1, 1):
            x = 128 + (62 if kind == "q" else 58) * s
            stroke_line([(x, y + 22), (x, y + 32)], (214, 156, 40), 3)
            solid(oval(x, y + 39, 8), (255, 212, 90), True, 1.6)
    if "diademe" in extras:
        solid([(128, 66), (138, 80), (128, 94), (118, 80)], (110, 226, 255), False, 1.6)
        fill([(128, 69), (128, 80), (121, 80)], (255, 255, 255))
    if "cicatrice" in extras:
        x = 128 + gap
        stroke_line([(x + 15, y - 40), (x + 3, y - 18)], up(color, -0.5), 6)
        stroke_line([(x + 15, y - 40), (x + 3, y - 18)], up(color, 0.6), 2.6)
        stroke_line([(x + 1, y + 24), (x - 3, y + 36)], up(color, 0.6), 2.6)
    if "fleur" in extras:
        for i in range(5):
            a = i * math.pi * 2 / 5 - math.pi / 2
            solid(oval(172 + 10 * math.cos(a), 54 + 10 * math.sin(a), 7.4), (255, 150, 180), False, 1)
        fill(oval(172, 54, 5.4), (255, 226, 110))
    if "laurier" in extras:
        for s in (-1, 1):
            for i in range(6):
                solid(oval(128 + (12 + i * 9) * s, 84 - i * i * 0.7, 10, 5, (-8 - i * 6) * s), (72, 176, 112) if i % 2 else (110, 208, 140), False, 1.2)
        solid(oval(128, 85, 6.4), (238, 72, 100), True, 1.2)
    return image.resize((256, 256), Image.LANCZOS)


def portraits():
    with multiprocessing.Pool(4) as pool:
        for name, image in zip(BOTS, pool.map(portrait, BOTS)):
            save(image, f"{OUT}/bots/{name}.png", 256)


# Logo : un cavalier à cheval sur deux cases, une moitié par camp.
KNIGHT = ("M 318 762 C 318 640 478 600 492 462 C 440 520 372 512 330 536 C 292 560 276 596 236 590 "
          "C 184 582 164 536 184 494 C 214 432 262 392 286 318 C 304 262 338 224 388 204 L 392 116 "
          "C 432 134 464 162 484 196 C 668 216 768 368 768 556 C 768 640 752 706 736 762 Z")
LEAF, NIGHT = ((168, 222, 118), (98, 164, 66)), ((38, 52, 58), (20, 28, 33))


def outline(path, steps=40):
    tokens, points, i = path.split(), [], 0
    while tokens[i] != "Z":
        count = 6 if tokens[i] == "C" else 2
        v = [float(t) for t in tokens[i + 1:i + 1 + count]]
        i += 1 + count
        if count == 2:
            points.append((v[0], v[1]))
            continue
        a = points[-1]
        for step in range(1, steps + 1):
            u, w = step / steps, 1 - step / steps
            points.append(tuple(w ** 3 * a[q] + 3 * w * w * u * v[q] + 3 * w * u * u * v[q + 2] + u ** 3 * v[q + 4] for q in (0, 1)))
    return points


def mark():
    n, s = 2000, 2
    tile, piece, left = (Image.new("L", (n, n), 0) for _ in range(3))
    draw = ImageDraw.Draw(tile)
    draw.rounded_rectangle([0, 0, n, n], 250 * s, fill=255)
    draw.rectangle([488 * s, 0, 512 * s, n], fill=0)
    draw = ImageDraw.Draw(piece)
    grow = lambda v: ((v - 500) * 1.087 + 500) * s  # le cavalier est dessiné dans une case de 920
    draw.polygon([(grow(x), grow(y)) for x, y in outline(KNIGHT)], fill=255)
    draw.rounded_rectangle([grow(v) for v in (262, 790, 780, 868)], 33 * s, fill=255)
    draw.ellipse([grow(v) for v in (352, 300, 404, 352)], fill=0)
    ImageDraw.Draw(left).rectangle([0, 0, 500 * s, n], fill=255)
    leaf, night = (ramp((n, n), *colors) for colors in (LEAF, NIGHT))
    image = Image.composite(leaf, night, left)
    image.paste(Image.composite(night, leaf, left), (0, 0), piece)
    image = image.convert("RGBA")
    image.putalpha(tile)
    return image.resize((1024, 1024), Image.LANCZOS)


def icon():
    square, symbol = Image.new("RGB", (1024, 1024), (10, 15, 18)), mark().resize((900, 900), Image.LANCZOS)
    square.paste(symbol, (62, 62), symbol)
    square.resize((256, 256), Image.LANCZOS).save(ROOT + "/icon.jpg", quality=95, progressive=False)


def logo():
    folder = os.path.join(ROOT, "..", "logo")
    os.makedirs(folder, exist_ok=True)
    symbol = mark()
    save(symbol.resize((256, 256), Image.LANCZOS), OUT + "/logo.png")
    save(symbol, folder + "/switchess.png")
    font = ImageFont.truetype(ROOT + "/fonts/Outfit.ttf", 300)
    font.set_variation_by_name("SemiBold")
    for name, ink, accent in (("fond-sombre", (245, 247, 248), (150, 205, 105)), ("fond-clair", (24, 34, 40), (84, 146, 54))):
        image = Image.new("RGBA", (2100, 400), (0, 0, 0, 0))
        small = symbol.resize((400, 400), Image.LANCZOS)
        image.paste(small, (0, 0), small)
        draw = ImageDraw.Draw(image)
        draw.text((470, 196), "Swit", font=font, fill=ink, anchor="lm")
        x = 470 + draw.textlength("Swit", font=font)
        draw.text((x, 196), "Chess", font=font, fill=accent, anchor="lm")
        save(image.crop((0, 0, int(x + draw.textlength("Chess", font=font)) + 10, 400)), f"{folder}/switchess-{name}.png")
    rgb = lambda c: "#%02x%02x%02x" % c
    ramps = "".join(f'<linearGradient id="{k}" gradientUnits="userSpaceOnUse" x1="0" y1="0" x2="0" y2="1000"><stop stop-color="{rgb(a)}"/>'
                    f'<stop offset="1" stop-color="{rgb(b)}"/></linearGradient>' for k, (a, b) in (("v", LEAF), ("n", NIGHT)))
    shape = f'<g transform="translate(-43.5 -43.5) scale(1.087)"><path fill-rule="evenodd" d="{KNIGHT} M 352 326 A 26 26 0 1 0 404 326 A 26 26 0 1 0 352 326 Z"/><rect x="262" y="790" width="518" height="78" rx="30"/></g>'
    with open(folder + "/switchess.svg", "w", encoding="utf-8") as out:
        out.write(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1000 1000"><defs>{ramps}<clipPath id="t"><rect width="1000" height="1000" rx="250"/></clipPath>'
                  '<clipPath id="g"><rect width="488" height="1000"/></clipPath><clipPath id="d"><rect x="512" width="488" height="1000"/></clipPath></defs>'
                  '<g clip-path="url(#t)"><rect width="488" height="1000" fill="url(#v)"/><rect x="512" width="488" height="1000" fill="url(#n)"/>'
                  f'<g clip-path="url(#g)" fill="url(#n)">{shape}</g><g clip-path="url(#d)" fill="url(#v)">{shape}</g></g></svg>\n')


for step in sys.argv[2:] or ("pieces", "boards", "badges", "portraits", "icon", "logo"):
    globals()[step]()
