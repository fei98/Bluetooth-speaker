"""Export RGB565 panel renders from the host checks at their native resolution."""
import re
import struct
import subprocess
import zlib
from pathlib import Path
from PIL import Image

src = Path("local/glyphs.h").read_text(encoding="ascii")
ids, offsets = [[int(n) for n in s.split(",") if n.strip()]
                for s in re.findall(r"\[\]=\{([^}]+)\}", src)]
packed = bytes.fromhex("".join(re.findall(r"\\x(..)", src)))
with open("local/menu.glyphs", "wb") as out:
    out.write(struct.pack("<H" + "H" * len(ids), len(ids), *ids))
    for a,b in zip(offsets, offsets[1:]):
        out.write(zlib.decompress(packed[a:b], -15))
subprocess.run(["local/screen_check.exe"], check=True)
for path in Path("local").glob("menu-*.ppm"):
    with Image.open(path) as im:
        im.save(path.with_suffix(".png"))
