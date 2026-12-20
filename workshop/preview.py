# Desenha a capa da Oficina (512 x 512): python workshop/preview.py
from PIL import Image, ImageDraw, ImageFont
K = 2
im = Image.new('RGB', (512 * K, 512 * K), (24, 27, 31)); d = ImageDraw.Draw(im)
f = lambda n, bold=True: ImageFont.truetype('segoeuib.ttf' if bold else 'segoeui.ttf', n * K)
P = lambda pts: [(x * K, y * K) for x, y in pts]
d.text((36 * K, 30 * K), 'Sewage Slope', font=f(58), fill=(240, 240, 235))
d.text((36 * K, 92 * K), 'Planner', font=f(58), fill=(240, 240, 235))
ground = [(0, 232), (90, 240), (170, 262), (255, 236), (330, 205), (400, 222), (512, 268)]
d.polygon(P(ground + [(512, 512), (0, 512)]), fill=(66, 50, 37)); d.line(P(ground), fill=(160, 118, 78), width=6 * K, joint='curve')
d.line(P([(60, 300), (190, 340)]), fill=(92, 200, 110), width=12 * K)
x0, y0, x1, y1 = 190, 340, 335, 268
for i in range(0, 8, 2):
    a, b = i / 7, (i + 1) / 7
    d.line(P([(x0 + (x1 - x0) * a, y0 + (y1 - y0) * a), (x0 + (x1 - x0) * b, y0 + (y1 - y0) * b)]), fill=(232, 80, 66), width=12 * K)
d.line(P([(335, 268), (460, 322)]), fill=(92, 200, 110), width=12 * K)
for x, y in [(60, 300), (190, 340), (335, 268), (460, 322)]:
    d.ellipse([(x - 11) * K, (y - 11) * K, (x + 11) * K, (y + 11) * K], fill=(240, 240, 235))
d.text((36 * K, 410 * K), 'Will it flow?', font=f(44), fill=(240, 240, 235))
d.text((36 * K, 462 * K), 'Test it before you build', font=f(24, False), fill=(214, 204, 190))
im.resize((512, 512), Image.LANCZOS).save('workshop/previewimage.png')
