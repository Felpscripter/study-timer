"""Generates apps/windows/resources/icon.png and icon.ico (requires Pillow)."""
import math
import os

from PIL import Image, ImageDraw

S = 1024
img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
d = ImageDraw.Draw(img)
d.rounded_rectangle([32, 32, S - 32, S - 32], radius=200,
                    fill=(0, 0, 0, 255), outline=(64, 64, 64, 255), width=6)
d.rounded_rectangle([S // 2 - 70, 150, S // 2 + 70, 215], radius=28,
                    fill=(237, 237, 237, 255))
d.rectangle([S // 2 - 22, 205, S // 2 + 22, 275], fill=(237, 237, 237, 255))
box = [212, 262, S - 212, S - 150]
d.ellipse(box, outline=(237, 237, 237, 255), width=52)
cx, cy = S // 2, (box[1] + box[3]) // 2
ang = math.radians(-50)
r = (box[2] - box[0]) // 2 - 95
d.line([cx, cy, cx + r * math.cos(ang), cy + r * math.sin(ang)],
       fill=(237, 237, 237, 255), width=44)
d.ellipse([cx - 42, cy - 42, cx + 42, cy + 42], fill=(237, 237, 237, 255))

src = os.path.join(os.path.dirname(__file__), "..", "apps", "windows", "resources")
img.save(os.path.join(src, "icon.png"))
img.save(os.path.join(src, "icon.ico"),
         sizes=[(16, 16), (24, 24), (32, 32), (48, 48),
                (64, 64), (128, 128), (256, 256)])
print("icon generated")
