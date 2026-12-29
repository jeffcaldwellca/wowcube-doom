import sys                               # more levels: --packs CUBE9
sys.path.insert(0, "."); sys.dont_write_bytecode = True
from tools.conv import pack
pack.PACKS["CUBE1"] = {"maps": ["E1M1"], "base": 1, "mips": 1, "greedy": False, "xshift": 1, "ui_exclude": ("HELP1", "CREDIT", "TITLEPIC", "WIMAP0"), "ui_half": (), "demo": False, "doomx": False}
pack.PACKS["CUBE9"] = {**pack.PACKS["CUBE1"], "maps": [f"E1M{i}" for i in range(1, 10)]}
import runpy; sys.argv = ["tools.conv"] + sys.argv[1:]; runpy.run_module("tools.conv", run_name="__main__")
