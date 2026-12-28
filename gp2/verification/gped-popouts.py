"""Window defaults and deliberate docking. Run with gped-tools-private.sh popouts."""
from copy import deepcopy
from pathlib import Path
import runpy
import types

a = types.SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("gped-tools.py")), run_name="audit"))
w = a.open_map("motorway-workshop")
initial = deepcopy(w.p)

def floating(panel):
    a.pump(4)
    assert panel.isVisible() and panel.isFloating() and panel.isWindow(), panel.objectName()
    assert panel.titleBarWidget().attach.isVisible()
    assert panel.screen().availableGeometry().contains(panel.frameGeometry().center()), panel.frameGeometry()

assert len(w.docks) == 7
for name, panel in w.docks.items():
    assert panel.isHidden() and panel.isFloating(), name
    action = panel.toggleViewAction()
    action.trigger()
    floating(panel)
    panel.move_bar.attach.click()
    assert not panel.isFloating()
    w.toggle_panels()
    assert panel.isHidden()
    w.toggle_panels()
    assert panel.isVisible() and not panel.isFloating()
    action.trigger()
    assert panel.isHidden()
    action.trigger()
    floating(panel)
    panel.move_bar.attach.click()
    panel.close()
    w.panel(name)
    floating(panel)
    panel.close()
    print("Open, Dock, F6, Window, close and reopen", name)

for kind in ("SHP", "actor", "Target"):
    browser = w.browse(kind)
    assert browser.isWindow() and browser.dock is None
    browser.pin.click()
    assert browser.dock.isVisible() and w.browse(kind).dock is browser.dock
    browser.dock.close()
    assert w.browse(kind) is browser and browser.dock is None and browser.isVisible()
    browser.hide()
    print("Asset pop-out", kind)

for entry in ("Block", "Road", "Plan route", "Terrain blocks"):
    w.close_browsers()
    w.commands[entry].trigger()
    ui = w.construction
    floating(ui)
    ui.move_bar.attach.click()
    assert not ui.isFloating()
    w.commands["Block"].trigger()
    assert not ui.isFloating()
    w.commands["Road"].trigger()
    assert not ui.isFloating()
    ui.close()
    w.commands[entry].trigger()
    floating(ui)
    print("First open, explicit Dock, switch and reopen", entry)
w.close_browsers()
assert w.p == initial and not w.dirty() and not w.history
w.panel("Scene")
w.docks["Scene"].move_bar.attach.click()
w.save_layout("layouts/Attached")
assert w.close()
w = a.open_map("motorway-workshop")
floating(w.docks["Scene"])
assert all(panel.isFloating() for panel in w.docks.values())
w.restore_layout("layouts/Attached")
a.pump(4)
assert w.docks["Scene"].isVisible() and not w.docks["Scene"].isFloating()
w.default_layout()
assert all(panel.isFloating() and panel.isHidden() for panel in w.docks.values())
assert not w.dirty() and not w.history and w.close()
print("Automatic restart, named layout and Reset workspace passed")
