"""City W1/W8 measurements. Use a disposable Motorway Workshop with the private runner."""
import runpy
import types
import sys
import time
import resource
from pathlib import Path
from statistics import median
from PySide6.QtWidgets import QAbstractButton,QLineEdit,QComboBox,QSpinBox,QToolButton
from PySide6.QtCore import QPoint
from qt_theme import CHOICES

a=types.SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name('gped-tools.py')),run_name='audit'))
tag=sys.argv[1]
(a.home/"shots").mkdir(exist_ok=True)
w=a.open_map('motorway-workshop')
w.show_views('Four','plan')
s=a.clock()
w.commands['Block'].trigger()
u=w.construction
u.setFloating(True)
u.resize(1050,770)
a.pump()
out={'window':a.elapsed(s)}
a.wait(lambda:u.index is not None,180)
out.update(ready=a.elapsed(s),designs=len(u.rows),slots=len(u.index.rows),errors=list(u.index.errors))
u.pick('0/26')
u.scope.setCurrentText("All")
def settle(ms):
 end=a.clock()+ms*.001
 while a.clock()<end:a.pump(1);time.sleep(.003)
def query(q):
 u.query.setText(q)
 u.delay.stop()
 s=a.clock();u.refresh()
 return a.elapsed(s)
def visible(b):
 return b.isVisible() and u.rect().contains(b.mapTo(u,b.rect().center())) and not isinstance(b.parentWidget(),(QLineEdit,QSpinBox))
def stats():
 return [u.width(),u.size().height(),sum(visible(b) for t in (QAbstractButton,QLineEdit,QComboBox) for b in u.findChildren(t))]
def shot(name):
 settle(180)
 a.screenshot(u,'shots/'+tag+name)
print(out)
shot('initial')
if hasattr(u,'grid'):
 a.wait(lambda:not u.grid.task and not u.grid.pulse.isActive(),60)
 shot('loaded')
out['initial']=stats()
out['filter']=[query(q) for q in ['bridge','','junction','W-M2/79','P-M17/12']*2]
def select(ref):
 for n in range(u.tree.topLevelItemCount()):
  i=u.tree.topLevelItem(n)
  if i.data(0,a.Qt.UserRole)[0]==ref:
   s=a.clock();u.tree.setCurrentItem(i);a.pump(6)
   assert u.design['source']==ref
   return a.elapsed(s)
 raise ValueError(ref)
out['selection']=[select('P-M17/'+str(n)) for n in [127,125,123,128,127]]
settle(2200)
shot('wide')
out['selected']=stats()
print(out)
u.resize(755,675);shot('medium')
w.resize(1366,920)
u.setFloating(False);w.resizeDocks([u],[372],a.Qt.Horizontal);shot('dock')
if hasattr(u,'grid'):
 w.resizeDocks([u],[580],a.Qt.Vertical)
 shot('tall')
u.setFloating(True);u.resize(1050,770)
query('')
view=u.grid if hasattr(u,'grid') else u.tree
bar=view.verticalScrollBar()
settle(1100)
out['scroll']=[]
for n in range(20):
 s=a.clock();bar.setValue(round(n*bar.maximum()/19));a.pump(4);out['scroll'].append(a.elapsed(s))
query('P-M17/12')
select('P-M17/127')
out['layouts']=[]
for theme in CHOICES:
 for scale in ('100','125','150','175','200','Auto'):
  w.prefs.setValue('appearance',theme)
  w.prefs.setValue('scale',scale)
  w.apply_style()
  for width,height in ((1050,770),(755,675),(372,560)):
   u.resize(width,height)
   settle(50)
   row=[theme,scale,width,*stats(),visible(u.replace),visible(u.use)]
   out['layouts'].append(row)
   if scale=='100':a.screenshot(u,f'shots/{tag}-{theme}-{width}')
print(len(out['layouts']),out['layouts'][:3])
if hasattr(u,'grid'):
 assert all(row[-2] and not row[-1] for row in out['layouts'])
 assert not u.grid.failures,u.grid.failures
out['peak_KiB']=resource.getrusage(resource.RUSAGE_SELF).ru_maxrss
a.dump(tag,out)
w.prefs.setValue('scale','100')
w.prefs.setValue('appearance','Dark')
w.close()
a.pump()
