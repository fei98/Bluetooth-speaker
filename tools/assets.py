"""Generate missing or stale assets before PlatformIO scans the sources."""
import os
from pathlib import Path
import subprocess
import sys

Import("env")
root=Path(env.subst("$PROJECT_DIR"))

def build_asset(target, script, *sources):
    out=root/'local'/target
    generator=root/'tools'/script
    for source in sources:
        if not source.is_file():
            raise FileNotFoundError(f"Asset source missing: {source}")
    if not out.is_file() or out.stat().st_mtime < max(p.stat().st_mtime for p in (*sources,generator)):
        subprocess.run([sys.executable,str(generator)],cwd=root,check=True)

if not env.IsCleanTarget():
    font=Path(os.environ.get('PIXEL_SHOP_FONT','C:/Windows/Fonts/NotoSansSC-VF.ttf'))
    build_asset('glyphs.h','make_font.py',font)
    build_asset('dance.h','make_art.py',root/'art/singer.svg',root/'art/dance.py')
    build_asset('orbit.h','../art/orbit.py',root/'art/orbit.py')
