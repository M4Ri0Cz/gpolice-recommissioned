"""Separate cold catalogue, validation, linking and package creation on both editors."""
import importlib.util
from pathlib import Path
spec = importlib.util.spec_from_file_location("audit", Path(__file__).with_name("gped-tools.py"))
a = importlib.util.module_from_spec(spec)
spec.loader.exec_module(a)
from project import validate
from build import linked_assets, compile_project
from asset_browser import BrowserIndex

w = a.open_map("relay-shift")
def timed(fn):
    start = a.clock()
    fn()
    return a.elapsed(start)

out = {}
for family in ("SHP", "actor"):
    out[family] = [timed(lambda: BrowserIndex(family, w.k)) for i in range(4)]
out["validation"] = [timed(lambda:validate(w.p)) for i in range(20)]
out["link"] = [timed(lambda:linked_assets(w.p)) for i in range(10)]
out["compile"] = [timed(lambda:compile_project(w.p,a.home/("package"+str(i)))) for i in range(3)]
print(out)
a.dump("costs",out)
w.close()
