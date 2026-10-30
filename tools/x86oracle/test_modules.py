"""Phase 0 check: the oracle loads every Blue Byte module together and runs
an exported function of the engine DLLs against a Python model.

    uv run -q --with unicorn==2.1.1 --with pefile python -I tools/x86oracle/test_modules.py

GfxEngine IGfxEngine::ConvertRgbToHicol (static, stdcall, r,g,b -> 16 bit):
the default pixel format is RGB565 and each channel is scaled with rounding,
c * max / 255 rounded to nearest (not c >> shift).
"""

import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from oracle import Oracle  # noqa: E402

MODULES = ["S4_Main.exe", "GfxEngine.dll", "GuiEngine2.dll", "EventEngine.dll",
           "SoundEngine.dll", "VideoEngine.dll", "EconomyAI.dll", "MapAccess.dll",
           "MapGenerator.dll", "SaveGameAccess.dll", "Utility.dll", "RTComp.dll",
           "BB_Support.dll", "S4_BBGCClient.dll"]


def model_565(r, g, b):
    q = lambda c, m: (c * m + 127) // 255
    return (q(r, 31) << 11) | (q(g, 63) << 5) | q(b, 31)


def main():
    o = Oracle(MODULES)
    o.stub_crt()
    f = o.export("GfxEngine.dll", "?ConvertRgbToHicol@IGfxEngine@@SGGHHH@Z")
    cases = [(c, 0, 0) for c in range(256)] + [(0, c, 0) for c in range(256)] + \
            [(0, 0, c) for c in range(256)]
    rnd = random.Random(4)
    cases += [(rnd.randrange(256), rnd.randrange(256), rnd.randrange(256)) for _ in range(2000)]
    bad = 0
    for rgb in cases:
        got = o.call(f, stack=list(rgb))[0] & 0xFFFF
        if got != model_565(*rgb):
            bad += 1
            if bad <= 5:
                print(f"ConvertRgbToHicol{rgb}: original {got:#06x}, model {model_565(*rgb):#06x}")
    print(f"ConvertRgbToHicol: {len(cases) - bad}/{len(cases)} match")
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
