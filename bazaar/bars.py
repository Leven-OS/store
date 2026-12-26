# SPDX-License-Identifier: GPL-3.0-or-later
# Store front page banners from our wallpapers. Needs Pillow
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
here = Path(__file__).parent
# name: wallpaper, vertical crop center, banner height, heading, subtitle
BARS = {
    'intro': ('mint', .62, 220, 'Co budete potřebovat?', 'Prověřené aplikace, které znáte z Windows, nebo jejich dobrá náhrada.'),
    'work': ('blue', .60, 132, 'Práce a dokumenty', 'Wordové soubory, tabulky, pošta a skenování'),
    'people': ('apricot', .60, 132, 'Zprávy a hovory', 'Rodina, přátelé i vzdálená pomoc'),
    'photos': ('raspberry', .60, 132, 'Photos, video a music', 'Od úpravy fotek po střih videa'),
    'games': ('purple', .60, 132, 'Games', 'Steam, Epic i tabs na odpoledne'),
    'kids': ('stone', .60, 132, 'Děti a učení', 'Bez reklam a nákupů'),
}
def textFont(fontWeight, body): return ImageFont.truetype(str(here / f'../design/fonts/Sora-{fontWeight}.ttf'), body)
for name, (wallpaper, center, tallness, headline, sentence) in BARS.items():
    t = Image.open(here / f'../design/wallpapers/{wallpaper}.jpg').convert('RGB')
    s = 2000; v = round(s * tallness / 1000); t = t.resize((s, round(t.height * s / t.width)), Image.LANCZOS)
    y = min(max(0, round(t.height * center - v / 2)), t.height - v); t = t.crop((0, y, s, y + v))
    # darken the left so the text stays readable
    mask = Image.new('L', (s, 1)); mask.putdata([round(205 * max(0, 1 - x / (s * .72)) ** .8 + 25) for x in range(s)])
    t = Image.composite(Image.new('RGB', (s, v), (8, 14, 18)), t, mask.resize((s, v)))
    t.save(here / f'pictures/{name}.jpg', quality=88)
    big = tallness > 150; m = 2; n = Image.new('RGBA', (760 * m, tallness * m), (0, 0, 0, 0)); d = ImageDraw.Draw(n)
    f1, f2 = textFont(500, (34 if big else 24) * m), textFont(400, (15 if big else 14) * m)
    h = (34 if big else 24) * m + 18 * m + 14 * m; y = (tallness * m - h) // 2
    d.text((32 * m, y), headline, font=f1, fill=(255, 255, 255, 255)); d.text((32 * m, y + (52 if big else 40) * m), sentence, font=f2, fill=(255, 255, 255, 215))
    n.save(here / f'pictures/{name}-textLabel.png')
