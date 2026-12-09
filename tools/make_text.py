# Builds assets/ui-text.png: every piece of menu text as one picture (the assets have no font).
# Each text line is drawn in its own 1024 x 96 band; line i starts at y = 96 * i.
# Run from the repo root:  python3 tools/make_text.py   (needs Pillow and DejaVu fonts)
from PIL import Image, ImageDraw, ImageFont
BOLD = '/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'
LINES = [  # (text, size) -- the order must match enum TextLine in platformer/Game.h
    ('ASTRO RUN', 84),
    ('Press ENTER to start', 40),
    ('ESC to quit', 30),
    ('PAUSED', 72),
    ('ESC or P: resume     Q: quit to menu', 30),
    ('LEVEL COMPLETE!', 64),
    ('GAME OVER', 72),
    ('Press ENTER for the menu', 36),
    ('Arrows: move   Z: jump / wall jump   C: dash   ESC: pause', 24),
    ('Find the 3 keys, stomp slimes, grab gems, reach the flag!', 26),
    ('TIME UP', 72),
    ('GEMS', 34),
    ('TIME', 34),
    ('The exit is locked: find all 3 keys!', 34),
]
W, H = 1024, 96
img = Image.new('RGBA', (W, H * len(LINES)), (0, 0, 0, 0))
d = ImageDraw.Draw(img)
widths = []
for i, (text, size) in enumerate(LINES):
    font = ImageFont.truetype(BOLD, size)
    box = d.textbbox((0, 0), text, font=font, stroke_width=4)
    w, h = box[2] - box[0], box[3] - box[1]
    d.text((-box[0], i * H + (H - h) // 2 - box[1]), text, font=font, fill=(255, 255, 255, 255),
           stroke_width=4, stroke_fill=(40, 40, 60, 255))
    widths.append(w)
img.save('assets/ui-text.png')
print('widths =', widths)
