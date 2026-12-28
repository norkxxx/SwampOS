"""Generate freestanding editor source subsets from the pinned upstream tree."""
from pathlib import Path
import xml.etree.ElementTree as ET
import re
root=Path(__file__).resolve().parents[1]
src=root/"applications/system"
xml=root/"third_party/notepad-plus-plus/PowerEditor/src/langs.model.xml"
langs={lang.get("name"):lang for lang in ET.parse(xml).iter("Language")}
lines=["// Notepad++ PowerEditor langs.model.xml subset. See third_party/notepad-plus-plus/LICENSE."]
for name in ["cpp","c","python","javascript.js","rust","lua","asm","json","bash"]:
    tokens=set()
    for entry in langs[name].findall("Keywords"):
        if entry.get("name") in {"instre1","type1","instre2"}:
            tokens.update(w for w in (entry.text or "").split() if re.fullmatch(r"[a-zA-Z_]\w{0,31}",w,re.ASCII))
    lines.append('" '+' '.join(sorted(tokens))+' ", // '+name)
(src/"keywords.inc").write_text('\n'.join(lines)+'\n')
algo=(root/"third_party/libresprite/src/doc/algo.cpp").read_text()
a=algo.index("// Algorightm from Allegro")
b=algo.index("void algo_line_float",a)
c=algo.index("/* Helper function for the ellipse drawing",b)
d=algo.index("// Algorightm from Allegro (allegro/src/spline",c)
code=algo[:algo.index("#ifdef HAVE_CONFIG_H")]+algo[a:b]+algo[c:d]
(src/"raster.inc").write_text("// Integer-only subset from LibreSprite src/doc/algo.cpp. License in third_party/libresprite/src/doc.\n"+code.rstrip()+"\n")
