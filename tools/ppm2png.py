#!/usr/bin/env python3
"""Convert every out/*.ppm written by the host build into a .png."""
import sys
from pathlib import Path
from PIL import Image

out = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parent.parent / "out"
for ppm in sorted(out.glob("*.ppm")):
    Image.open(ppm).save(ppm.with_suffix(".png"))
    ppm.unlink()
    print(ppm.with_suffix(".png"))
