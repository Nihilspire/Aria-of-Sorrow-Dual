"""sheet.py - checks the mock-ups, saves them at the top screen's size (1920x1080) in Renders/Graphics ideas and makes the overview. Run looks.py and three.py first"""
import os, numpy as np, scene as SC
from PIL import Image, ImageDraw, ImageFont
L = SC.P + 'looks/'; dst = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', 'Renders', 'Graphics ideas') + '/'; os.makedirs(dst, exist_ok=True)
names = sorted(f[:-4] for f in os.listdir(L) if f.endswith('.png')); assert len(names) == 12, names
for n in names:
    im = Image.open(L + n + '.png'); g = np.array(im.convert('L')); assert im.size == (1988, 1120) and (g < 3).mean() < .12, (n, (g < 3).mean()); im.resize((1920, 1082), Image.LANCZOS).crop((0, 1, 1920, 1081)).save(dst + n + '.png', optimize=False)
W, H, G, T = 940, 529, 24, 54; rows = (len(names) + 2) // 3; sh = Image.new('RGB', (3 * W + 4 * G, rows * (H + T) + G * (rows + 1)), (18, 18, 24)); dr = ImageDraw.Draw(sh)
ft = next((f for f in ('/mnt/c/Windows/Fonts/segoeuib.ttf', '/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf') if os.path.exists(f))); ft = ImageFont.truetype(ft, 34)
for i, n in enumerate(names): x, y = G + i % 3 * (W + G), G + i // 3 * (H + T + G); dr.text((x + 2, y + 2), n, font=ft, fill=(240, 236, 224)); sh.paste(Image.open(dst + n + '.png').resize((W, H), Image.LANCZOS), (x, y + T))
sh.save(dst + 'All of them.png'); print(sh.size, sorted(os.listdir(dst)))
