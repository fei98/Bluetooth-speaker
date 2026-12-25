"""Encode the RGB565 frame stream produced by the native clock check."""
from pathlib import Path
import numpy as np
from PIL import Image

root=Path(__file__).resolve().parents[1]/'local'
a=np.fromfile(root/'clock-frames.raw',dtype='<u2').reshape(80,320,480)
rgb=np.stack(((a>>11)*255//31,((a>>5)&63)*255//63,(a&31)*255//31),axis=-1).astype('uint8')
palette=Image.fromarray(rgb[::10].reshape(-1,480,3)).quantize(256)
frames=[Image.fromarray(frame).quantize(palette=palette,dither=Image.Dither.NONE) for frame in rgb]
frames[0].save(root/'orbit-firmware.gif',save_all=True,append_images=frames[1:],loop=0,duration=100,optimize=False,disposal=1)
with Image.open(root/'orbit-firmware.gif') as check:
    assert check.n_frames==80 and check.size==(480,320)
    for i in range(80):
        check.seek(i)
        assert check.info['duration']==100
        check.load()
    print('Preview verified: 480x320, 80 frames, 8 seconds')
