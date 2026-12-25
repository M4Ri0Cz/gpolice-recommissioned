"""Rail and field access in representative editor layouts."""
import importlib.util
from pathlib import Path
from PySide6.QtCore import QEvent, Qt
from PySide6.QtWidgets import QMenu

spec = importlib.util.spec_from_file_location("audit", Path(__file__).with_name("gped-tools.py"))
a = importlib.util.module_from_spec(spec)
spec.loader.exec_module(a)
w = a.open_map("relay-shift")
w.select("relay")
w.commands["Sample existing"].trigger()
w.focus()
rows = []
for theme in ("Graphite","System"):
    for scale in ("Auto","100","125","150","175","200"):
        w.prefs.setValue("appearance",theme)
        w.prefs.setValue("scale",scale)
        w.apply_style()
        for width,height in ((520,375),(1024,700),(1366,768),(1920,1080)):
            w.resize(width,height)
            w.default_layout()
            for mode in ("Single","Pair","Four"):
                w.show_views(mode,"plan")
                for tool in ("Scenery","Lamp","Measure","Interactive Duplicate"):
                    w.commands[tool].trigger()
                    a.pump(3)
                    assert w.tool==tool and w.rapid.fields,(theme,scale,width,tool,w.statusBar().currentMessage())
                    assert not a.short(w.faces[tool]),(tool,width,theme,scale,w.rail.verticalScrollBar().value())
                    for field in (next(iter(w.rapid.fields.values())),list(w.rapid.fields.values())[-1]):
                        field.setFocus()
                        a.pump(4)
                        assert field.hasFocus() and field.visibleRegion().contains(field.rect().center()), (tool,theme,scale,width,field.rect(),field.visibleRegion())
                        assert field.accessibleName()
                        assert field.visibleRegion().boundingRect().width() >= field.fontMetrics().horizontalAdvance("-8388607")+8, (field.visibleRegion(),field.rect(),tool,width,theme,scale)
                    rows.append([theme,scale,width,mode,tool,w.width(),w.height(),
                        w.rail.verticalScrollBar().maximum(),w.props.horizontalScrollBar().maximum()])
                    if theme=="Graphite" and mode=="Four" and ((width==1366 and scale=="100") or (width==520 and scale=="200")):
                        a.screenshot(w,tool+str(width))
                assert not w.history
    print(theme,len(rows))
a.dump("fields",rows)
w.close()

