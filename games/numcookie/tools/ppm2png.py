import sys, glob, os
from PIL import Image
d = sys.argv[1]
for p in glob.glob(os.path.join(d, "*.ppm")):
    im = Image.open(p)
    im.resize((640, 480), Image.NEAREST).save(p[:-4] + ".png")
    os.remove(p)
