# Turns tools/fish3d_preview's raw 400x240 RGB frames into PNGs (x2) + a contact sheet.
import sys, glob, os
from PIL import Image
src, dst = sys.argv[1], sys.argv[2]
os.makedirs(dst, exist_ok=True)
ims = []
for f in sorted(glob.glob(os.path.join(src, "fish3d_*.rgb"))):
    im = Image.frombytes("RGB", (400, 240), open(f, "rb").read())
    name = os.path.basename(f)[:-4]
    im.resize((800, 480), Image.NEAREST).save(os.path.join(dst, name + ".png"))
    ims.append(im)
cols = 2
rows = (len(ims) + cols - 1) // cols
sheet = Image.new("RGB", (cols * 404, rows * 244), (20, 20, 30))
for i, im in enumerate(ims):
    sheet.paste(im, ((i % cols) * 404 + 2, (i // cols) * 244 + 2))
sheet.save(os.path.join(dst, "fish3d_sheet.png"))
print(len(ims), "frames")
