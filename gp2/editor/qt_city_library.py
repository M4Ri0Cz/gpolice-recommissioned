"""The Qt City dock. Task navigation changes scope, library filters never edit a map."""
from contextlib import ExitStack
from functools import partial
import re

from PySide6.QtCore import Qt, QTimer, QSignalBlocker, QSize
from PySide6.QtGui import QColor
from PySide6.QtWidgets import (QApplication,QWidget,QLabel,QTabWidget,QPushButton,QLineEdit,QSplitter,
    QTreeWidget,QTreeWidgetItem,QListWidgetItem,QCheckBox,QScrollArea,QGridLayout,
    QVBoxLayout,QBoxLayout,QStackedWidget,QSizePolicy,QAbstractItemView,QMenu,QToolButton,
    QDialog,QDialogButtonBox,QTableWidget,QTableWidgetItem,QHeaderView)
from qt_common import row,column,scroll,combo,label,spin
from qt_city_drag import BlockTree,DragGrip
from qt_city_gallery import Gallery
from qt_extend import Themes
from qt_views import ModelPreview
from city_catalogue import Catalogue,UNKNOWN
from construction import occupied,position,footprint,roads,expand,recipe
from block_library import SIDES,edges


def counted(number, noun):
    return f"{number:,} {noun}{'' if number == 1 else 's'}"


def title(text):
    field=label(text)
    field.setObjectName("workshopTitle")
    return field


def select(name,items):
    field=combo(items)
    field.setAccessibleName(name)
    field.setMinimumContentsLength(5)
    return field


def discreet(btn):
    btn.setSizePolicy(QSizePolicy.Maximum,QSizePolicy.Fixed)
    return btn


class Body(QWidget):
    def sizeHint(self):
        return QSize(344,590)

    def minimumSizeHint(self):
        return QSize(225,170)

    def ensureWidgetVisible(self,widget,*margin):
        pane=widget.parentWidget()
        while pane and pane is not self:
            if isinstance(pane,QScrollArea):
                pane.ensureWidgetVisible(widget,*margin)
            pane=pane.parentWidget()


class CityLibrary:
    def pref(self,name,default):
        return self.h.prefs.value("city/window/"+name,default,type=type(default))

    def remember(self,name,value):
        self.h.prefs.setValue("city/window/"+name,value)

    def fold(self,name,key,content):
        button=QToolButton()
        button.setText(name)
        button.setToolButtonStyle(Qt.ToolButtonTextBesideIcon)
        button.setCheckable(True)
        def toggle(on):
            content.setVisible(on)
            button.setArrowType(Qt.DownArrow if on else Qt.RightArrow)
            self.remember(key,on)
        button.setChecked(self.pref(key,False))
        toggle(button.isChecked())
        button.toggled.connect(toggle)
        return button

    def init_library(self):
        h=self.h
        self.starred=set(self.refs("stars"))
        self.catalogued=None
        self.related=None
        self.current_ref=None
        self.result_filter=None
        self.panes={}
        self.header_buttons=[]
        self.body=Body()
        self.setWidget(self.body)
        box=QVBoxLayout(self.body)
        box.setContentsMargins(6,5,6,5)
        box.setSpacing(5)
        self.browsing=False
        self.last_fit=""
        self.breadcrumb=label("Choose Block to pick a cell in Plan or 3D")
        self.breadcrumb.setObjectName("workshopTitle")
        self.tasks=["Place blocks","Edit contents","Build","Roads"]
        for i,text in enumerate(self.tasks):
            b=self.cmd(text,partial(self.activate_task,i))
            b.setCheckable(True)
            self.header_buttons.append(b)
        self.task_row=row(*self.header_buttons)
        self.task_choice=select("City task",self.tasks)
        self.task_choice.activated.connect(self.activate_task)
        self.objects=self.cmd("Objects",lambda:h.set_tool("Select"))
        self.objects.setToolTip("Return to object selection · keep the library open")
        self.objects.setCheckable(True)
        self.pop=self.cmd("Pop out",lambda:self.setFloating(True))
        self.topLevelChanged.connect(self.pop.setHidden)
        self.header=row(self.task_row,self.task_choice,discreet(self.objects),discreet(self.pop))
        self.flip=self.cmd("Preview",self.flip_pane)
        self.header.layout().addWidget(self.flip)
        self.header.layout().addStretch()
        self.scope_name=title("Cells")
        self.header.layout().addWidget(self.scope_name)
        box.addWidget(self.header)
        self.fit_state=label("Choose a source")
        self.target=row(self.breadcrumb,self.fit_state)
        box.addWidget(self.target)
        self.tabs=QTabWidget()
        self.tabs.tabBar().hide()
        box.addWidget(self.tabs,1)
        self.split=QSplitter()
        self.split.setChildrenCollapsible(False)
        self.split.setHandleWidth(6)
        self.split.splitterMoved.connect(self.save_split)
        self.split.splitterMoved.connect(lambda *_:self.reflow_rows.start(0))
        self.split_area=scroll(self.split)
        self.split_area.setFrameShape(QScrollArea.NoFrame)
        self.tabs.addTab(self.split_area,"Library")
        self.nav=QTreeWidget()
        self.nav.setAccessibleName("My library, block sets and original maps")
        self.nav.setHeaderHidden(True)
        self.nav.setIndentation(10)
        self.nav.setMinimumWidth(126)
        self.nav.setHorizontalScrollMode(QAbstractItemView.ScrollPerPixel)
        self.nav.header().setStretchLastSection(False)
        self.nav.header().setSectionResizeMode(QHeaderView.ResizeToContents)
        self.nav.currentItemChanged.connect(self.nav_change)
        self.nav.itemClicked.connect(self.navigate)
        self.nav.itemActivated.connect(self.navigate)
        self.split.addWidget(self.nav)
        panel,tools=column()
        tools.setContentsMargins(2,2,2,2)
        self.browser_pane=scroll(panel)
        self.browser_pane.setMinimumWidth(146)
        self.split.addWidget(self.browser_pane)
        self.scope=select("Block collection",["All","Recommended","My Prefabs","In Use","Recent","Favourites","Original review","Unavailable"])
        self.scale=select("Construction scale",["Blocks","Sub-blocks","Pavement"])
        self.family=select("Block set",["All sets"])
        self.category=select("Functional category",["All categories"])
        self.source=select("Original map",["All maps"])
        self.game=select("Game",["Both games","G-Police","Weapons of Justice"])
        self.region=select("Original district",["All districts"])
        self.sort=select("Library order",["Construction order","Source number","Original layout"])
        self.sort.setCurrentIndex(max(0,min(2,self.pref("sort",0))))
        self.query=QLineEdit()
        self.query.setAccessibleName("Search block sources")
        self.query.setPlaceholderText("Find a block or source…")
        self.query.setClearButtonEnabled(True)
        self.every=QCheckBox("Show duplicate sources")
        self.empty=QCheckBox("Include empty slots")
        self.exits=QLineEdit()
        self.exits.setAccessibleName("Required and excluded exits")
        self.exits.setPlaceholderText("E S -N")
        self.level=QCheckBox("Match current height")
        self.fit_filter=select("Recommended edge match",["Any evidence","Lanes","Floors","Both"])
        self.fit_side=select("Recommended · edge at destination",["All neighbours","North only","East only","South only","West only"])
        self.prefer=QCheckBox("Prefer current set")
        self.prefer.setToolTip("Rank designs like the target or its neighbours higher within equivalent evidence.")
        self.compatible=QCheckBox("Compatible only")
        self.compatible.setToolTip("One turn and height must match lanes and pavement at every occupied neighbour. Clearance needs a separate check.")
        self.fav_filter=self.cmd("★",self.favourites)
        self.fav_filter.setAccessibleName("Show favourites")
        self.fav_filter.setToolTip("Filter by favourite sources")
        self.fav_filter.setCheckable(True)
        self.extras,more=column()
        more.setContentsMargins(1,2,1,2)
        self.themes=Themes(self,more)
        self.themes.edit.setText("Collections…")
        self.themes.filter.setItemText(0,"All collections")
        self.themes.filter.setAccessibleName("Personal collections")
        more.addWidget(row(self.game,self.scale))
        more.addWidget(row(self.source,self.region))
        more.addWidget(self.sort)
        more.addWidget(row(self.every,self.empty))
        more.addWidget(row(self.compatible,self.prefer))
        more.addWidget(row(self.fit_side,self.fit_filter))
        more.addWidget(self.level)
        more.addWidget(title("Road exits   ·   + required   − excluded   · any"))
        pad=QWidget()
        compass=QGridLayout(pad)
        compass.setContentsMargins(0,0,0,0)
        compass.setSpacing(2)
        self.pad=[]
        for i,(x,y) in enumerate(((1,0),(2,1),(1,2),(0,1))):
            b=self.cmd(SIDES[i],partial(self.cycle_exit,SIDES[i]))
            b.setToolTip("Cycle through required, excluded and unrestricted")
            self.pad.append(b)
            compass.addWidget(b,y,x)
        compass.addWidget(self.exits,1,1)
        more.addWidget(pad)
        self.exits.textChanged.connect(self.sync_pad)
        self.sync_pad()
        self.more=self.fold("More filters","filters",self.extras)
        self.more.toggled.connect(lambda *_:self.reflow_rows.start(0))
        self.reset_filters=self.cmd("Reset filters",self.reset_filters_now)
        self.query_bar=row(self.query,discreet(self.fav_filter),self.more)
        tools.addWidget(self.query_bar)
        self.selectors=row(self.scope,self.family)
        tools.addWidget(self.selectors)
        self.display=select("Library view",["Isometric","Overhead","Compact","Technical"])
        self.display.setCurrentIndex(max(0,min(3,self.pref("view",0))))
        self.smaller=discreet(self.cmd("−",lambda:self.size_cards(-18)))
        self.larger=discreet(self.cmd("+",lambda:self.size_cards(18)))
        self.smaller.setAccessibleName("Smaller thumbnails")
        self.larger.setAccessibleName("Larger thumbnails")
        self.views=row(self.category,self.display,self.smaller,self.larger)
        tools.addWidget(self.views)
        self.chips=QWidget()
        self.chip_box=QGridLayout(self.chips)
        self.chip_box.setSpacing(3)
        self.chip_box.setContentsMargins(0,0,0,0)
        tools.addWidget(self.chips)
        tools.addWidget(self.extras)
        self.count=label("Reading installed libraries…")
        self.count.setAccessibleName("Catalogue status")
        self.count.setSizePolicy(QSizePolicy.Ignored,QSizePolicy.Preferred)
        self.page_number=QLabel()
        self.pager=row(discreet(self.cmd("‹",lambda:self.page(-1))),self.page_number,
                       discreet(self.cmd("›",lambda:self.page(1))))
        self.pager.setSizePolicy(QSizePolicy.Maximum,QSizePolicy.Fixed)
        tools.addWidget(row(self.count,self.pager))
        self.tree=BlockTree(self)
        self.tree.setAccessibleName("Block sources and poses")
        self.tree.setObjectName("asset-list")
        self.tree.setHeaderLabels(["Source / pose","Features and evidence"])
        self.tree.setUniformRowHeights(True)
        self.tree.setColumnWidth(0,168)
        self.tree.setAlternatingRowColors(True)
        self.tree.setMouseTracking(True)
        self.tree.setToolTip("Drag a whole block into Plan · select to preview · expand for other origins")
        self.hover=QTimer(self)
        self.hover.setSingleShot(True)
        self.hover.timeout.connect(self.hover_item)
        self.tree.itemEntered.connect(lambda *_:self.hover.start(280))
        self.grid=Gallery(self)
        self.grid.side=min(220,max(96,self.pref("size",124)))
        self.deck=QStackedWidget()
        self.deck.addWidget(self.grid)
        self.deck.addWidget(self.tree)
        self.deck.setMinimumHeight(162)
        tools.addWidget(self.deck,1)
        self.no_results=label("")
        self.no_results.hide()
        tools.addWidget(self.no_results)
        self.variants=select("Exact sources and technical variants",[])
        self.variants.activated.connect(self.pick_variant)
        tools.addWidget(self.variants)
        self.variants.hide()

        panel,inspect=column()
        inspect.setContentsMargins(4,2,4,2)
        self.inspector=scroll(panel)
        self.inspector.setMinimumWidth(152)
        self.split.addWidget(self.inspector)
        self.name=title("Block preview")
        self.star_button=discreet(self.cmd("☆",self.star))
        self.star_button.setToolTip("Toggle favourite for this exact source")
        self.star_button.setAccessibleName("Toggle block favourite")
        inspect.addWidget(row(self.name,self.star_button))
        self.viewer=ModelPreview(h,lambda msg:None)
        self.viewer.setAccessibleName("Block preview · drag to orbit")
        self.drag_grip=DragGrip(self)
        inspect.addWidget(self.viewer,1)
        self.view_controls=row(self.cmd("Frame block",self.focus_preview),self.cmd("Reset view",self.viewer.reset_view),self.cmd("Use as brush",self.brush))
        inspect.addWidget(self.view_controls)
        self.turn=select("Clockwise turn",["0°","90°","180°","270°"])
        self.turn.setMinimumContentsLength(4)
        self.height=spin(0,-32,31)
        self.height.setAccessibleName("Height steps")
        self.pose_bar=row(discreet(self.cmd("↶",lambda:self.rotate(-1))),self.turn,
                          discreet(self.cmd("↷",lambda:self.rotate(1))),QLabel("Height"),self.height,QLabel("steps"))
        inspect.addWidget(self.pose_bar)
        self.connections=label("Orbit with the left button · wheel to zoom")
        self.nearby=QCheckBox("Neighbours")
        self.nearby.setToolTip("Include adjoining blocks in the inspection view. Connection checks always include them.")
        self.nearby.setChecked(self.pref("nearby",False))
        self.nearby.toggled.connect(self.neighbours)
        inspect.addWidget(row(self.connections,self.nearby))
        self.inspect_actions=row(self.cmd("Connections",self.open_seams),self.cmd("Check fit",self.probe),self.cmd("Best fit",self.best))
        self.inspect_actions.layout().itemAt(2).widget().setToolTip("Clear manual rotation and height pins. Select the first result on this page only.")
        self.inspect_actions.layout().itemAt(0).widget().setToolTip("Inspect the target edge, heights and individual lane samples")
        self.inspect_actions.layout().itemAt(1).widget().setToolTip("Sample straight traffic on the preview. Check turns, gates and flight separately.")
        inspect.addWidget(self.inspect_actions)
        self.related_button=self.cmd("Related blocks",lambda:None)
        self.related_menu=QMenu(self.related_button)
        self.related_button.setMenu(self.related_menu)
        self.related_menu.aboutToShow.connect(self.related_actions)
        self.next_button=self.cmd("Find neighbour",lambda:None)
        next_menu=QMenu(self.next_button)
        for i,d in enumerate(("North","East","South","West")):
            next_menu.addAction(d,lambda checked=False,i=i:h.invoke(lambda:self.extend(i)))
        self.next_button.setMenu(next_menu)
        self.next_button.setToolTip("Move the target one cell and look for candidates. Use Roads for checked extensions.")
        self.find_bar=row(self.related_button,self.next_button)
        inspect.addWidget(self.find_bar)
        self.independent=QCheckBox("Independent copy")
        self.independent.setToolTip("Place a detached copy. Leave off to preserve the pinned prefab link.")
        self.link_status=label("")
        self.copy_options=row(self.independent,self.link_status)
        inspect.addWidget(self.copy_options)
        self.copy_options.hide()
        technical,detail=column()
        self.info=label("Drag to orbit · Wheel to zoom")
        self.info.setTextInteractionFlags(Qt.TextSelectableByMouse)
        self.metadata=label("")
        self.metadata.setTextInteractionFlags(Qt.TextSelectableByMouse)
        detail.addWidget(self.info)
        detail.addWidget(self.metadata)
        detail.addWidget(row(self.cmd("Frame in map",self.frame),self.cmd("Retry previews",self.retry)))
        self.details=self.fold("Source and placement details","details",technical)
        inspect.addWidget(self.details)
        inspect.addWidget(technical)
        self.technical=technical

        self.use=self.cmd("Place block",self.apply)
        self.repeat=QCheckBox("Repeat")
        self.repeat.setToolTip("Keep this design ready for another cell")
        self.continue_=QCheckBox("Continue")
        self.continue_.setToolTip("Follow the sole open road exit, or choose the next edge. Takes priority over Repeat.")
        self.replace=self.cmd("Replace…",lambda:self.apply(True))
        for field in (self.category,self.family,self.game,self.sort,self.region,self.fit_filter,self.fit_side):
            field.currentIndexChanged.connect(self.refresh)
        for field in (self.compatible,self.prefer):
            field.toggled.connect(self.refresh)
        self.source.currentIndexChanged.connect(self.change_source)
        self.display.currentIndexChanged.connect(self.change_view)
        self.scope.currentTextChanged.connect(self.change_view)
        self.scale.currentIndexChanged.connect(self.change_view)
        return box

    def finish_library(self,box):
        self.tabs.setMinimumHeight(48)
        self.street.bar.layout().itemAt(0).widget().setText("Check adjoining cell")
        self.street.multi.setText("Plan route")
        self.seams=self.cmd("Inspect connections",self.open_seams)
        self.street.bar.layout().addWidget(self.seams)
        self.street.pane.widget().layout().insertWidget(0,self.street.bar)
        self.control_rows.append(self.street.bar.layout())
        self.street.accept.setText("Place block")
        self.reason=label("")
        self.reason.setSizePolicy(QSizePolicy.Ignored,QSizePolicy.Preferred)
        self.reason.setMaximumHeight(self.fontMetrics().height()*3+6)
        self.after=row(self.repeat,self.continue_)
        self.after_menu=self.cmd("After…",lambda:None)
        actions=QMenu(self.after_menu)
        for checkbox in (self.repeat,self.continue_):
            action=actions.addAction(checkbox.text())
            action.setCheckable(True)
            action.setToolTip(checkbox.toolTip())
            action.toggled.connect(checkbox.setChecked)
            checkbox.toggled.connect(action.setChecked)
        self.after_menu.setMenu(actions)
        self.cancel_button=self.cmd("Cancel",self.dismiss)
        self.back_to_blocks=self.cmd("Back to blocks",lambda:self.activate_task(0))
        self.apply_stroke=self.cmd("Apply changes",self.accept_stroke)
        self.cancel_stroke=self.cmd("Cancel stroke",self.load)
        self.primary_buttons=[self.use,self.replace,self.street.accept,self.apply_stroke]
        for b in self.primary_buttons:b.setObjectName("use-asset")
        self.footer=row(self.after,self.reason,self.after_menu,self.back_to_blocks,self.cancel_stroke,self.apply_stroke,
                         self.street.cancel,self.street.accept,self.cancel_button,self.replace,self.use)
        self.footer.layout().setStretch(1,1)
        box.addWidget(self.footer)
        self.control_rows=[layout for layout in self.control_rows if not self.split.isAncestorOf(layout.parentWidget())
                           and layout.parentWidget() not in (self.header,self.target,self.task_row,self.footer)]
        self.density=None
        self.change_view()
        self.update_footer()
        self.reflow_rows.start(0)
        self.topLevelChanged.connect(self.restore_float)
        self.fit_timer=QTimer(self)
        self.fit_timer.setSingleShot(True)
        self.fit_timer.timeout.connect(self.save_float)

    def save_float(self):
        if self.isFloating() and self.isVisible() and not self.isMaximized() and self.width()>=330:
            self.remember("floating",self.size())

    def restore_float(self,on):
        if on:
            bounds=self.screen().availableGeometry().size()-QSize(28,42)
            self.resize(self.pref("floating",QSize(1120,785)).boundedTo(bounds))

    def save_split(self,*_):
        if self.density:
            self.remember(self.density,",".join(map(str,self.split.sizes())))

    def fit_layout(self):
        width=self.width()
        em=self.fontMetrics().height()
        compact=width<max(640,32*em)
        shape="stack" if compact else "medium" if width<max(910,50*em) else "wide"
        small=width<max(470,25*em)
        self.task_row.setVisible(not compact)
        self.task_choice.setVisible(compact)
        self.scope_name.setVisible(not small)
        self.nav.setVisible(shape=="wide")
        brief=compact and self.size().height()<540
        self.flip.setVisible(brief and self.tabs.currentIndex()==0)
        self.pop.setVisible(not self.isFloating() and not brief)
        inspect=brief and self.flip.text()=="Library"
        self.browser_pane.setVisible(not inspect)
        self.inspector.setVisible(not brief or inspect)
        opened=not brief or self.more.isChecked()
        self.selectors.setVisible(shape!="wide" and opened)
        self.views.setVisible(opened)
        if brief and not opened and not inspect and self.grid.currentItem():
            self.browser_pane.ensureWidgetVisible(self.deck,0,0)
        self.after.setVisible(not small and self.tabs.currentIndex()==0)
        self.after_menu.setVisible(small and self.tabs.currentIndex()==0)
        self.target.layout().setDirection(QBoxLayout.TopToBottom if small else QBoxLayout.LeftToRight)
        self.breadcrumb.setVisible(not (self.street.routes.active and self.tabs.currentIndex()==4))
        self.split.setMinimumHeight(610 if compact and not brief else 0)
        self.reason.setVisible(not small or self.tabs.currentIndex()!=0)
        self.after.layout().setDirection(QBoxLayout.LeftToRight)
        if shape!=self.density:
            self.density=shape
            self.split.setOrientation(Qt.Vertical if compact else Qt.Horizontal)
            sizes=self.pref(shape,{"wide":"198,444,400","medium":"0,400,350","stack":"0,325,320"}[shape])
            if re.fullmatch(r"\d+,\d+,\d+",sizes):self.split.setSizes([int(s) for s in sizes.split(",")])
        self.fit_timer.start(400)
        self.layout_controls()

    def flip_pane(self):
        self.flip.setText("Library" if self.flip.text()=="Preview" else "Preview")
        self.fit_layout()

    def layout_controls(self):
        if not hasattr(self,"fit_timer"):return
        for pane,rows in ((self.inspector,[self.view_controls,self.pose_bar,self.inspect_actions,self.find_bar]),
                          (self.browser_pane,[self.query_bar,self.views,self.selectors,*[self.extras.layout().itemAt(i).widget()
                            for i in range(self.extras.layout().count()) if self.extras.layout().itemAt(i).widget()]])):
            for section in rows:
                layout=section.layout()
                if not isinstance(layout,QBoxLayout):continue
                need=sum(layout.itemAt(i).widget().minimumSizeHint().width()+5 for i in range(layout.count()))
                layout.setDirection(QBoxLayout.TopToBottom if need>pane.viewport().width()-10 else QBoxLayout.LeftToRight)

    def activate_task(self,index):
        if index==0:
            browse=self.browsing
            self.h.enter_scope("Cells")
            if browse and self.tree.currentItem():self.select(self.tree.currentItem())
        elif index==1:self.h.enter_scope("Contents")
        else:
            self.h.set_scope("Cells")
            self.tabs.setCurrentIndex(2 if index==2 else self.street.tab)
        self.update_footer()

    def focus_preview(self):
        self.viewer.pan[:]=0
        self.viewer.zoom=1.
        self.viewer.queue_render()

    def neighbours(self,on):
        self.remember("nearby",on)
        if not self.browsing and self.design:self.h.invoke(self.show_design)

    def size_cards(self,delta):
        self.grid.side=max(96,min(220,self.grid.side+delta))
        self.remember("size",self.grid.side)
        self.grid.reflow()

    def change_view(self,*_):
        view=self.display.currentIndex()
        stock=not self.scale.currentIndex() and self.scope.currentText()!="My Prefabs"
        self.drag_grip.setVisible(stock and bool(self.current_ref or self.design))
        self.grid.compact=view==2
        self.grid.ticket+=1
        self.deck.setCurrentWidget(self.grid if stock and view!=3 else self.tree)
        self.display.setEnabled(stock)
        self.grid.reflow()
        self.remember("view",view)

    def retry(self):
        self.grid.failures.clear()
        self.grid.schedule()

    def cycle_exit(self,side):
        fields=self.exits.text().upper().split()
        state=side if side in fields else "-"+side if "-"+side in fields else ""
        fields=[f for f in fields if f not in (side,"-"+side)]
        if state!="-"+side:fields.append("-"+side if state else side)
        self.exits.setText(" ".join(fields))

    def sync_pad(self,*_):
        fields=self.exits.text().upper().split()
        for b,s,d in zip(self.pad,SIDES,("North","East","South","West")):
            state=1 if s in fields else 2 if "-"+s in fields else 0
            b.setText(("· ","+ ","− ")[state]+s)
            b.setAccessibleName(d+" · "+("any","required","excluded")[state])

    def favourites(self):
        self.scope.setCurrentText("All" if self.scope.currentText()=="Favourites" else "Favourites")

    def change_source(self,*_):
        with QSignalBlocker(self.region):
            self.region.clear()
            self.region.addItem("All districts")
            if self.index and self.source.currentIndex()>0:
                name=self.source.currentText()
                for n,r in self.index.city.maps:
                    if n==name:self.region.addItem("District "+str(r))
        self.refresh()

    def library_ready(self):
        index=self.index
        tags=sorted({s for v in self.themes.tags.values() for s in v})
        if self.catalogued is index:
            if tags!=self.collections:
                self.collections=tags
                self.themes.filter.setItemText(0,"All collections")
                root=self.nav.topLevelItem(3)
                root.takeChildren()
                for key in list(self.panes):
                    if key[0]=="tags":del self.panes[key]
                for name in tags:
                    it=QTreeWidgetItem([name])
                    it.setData(0,Qt.UserRole,("tags",name))
                    root.addChild(it)
                    self.panes["tags",name]=it
            return
        self.collections=tags
        if not hasattr(index,"city"):index.city=Catalogue(index)
        self.catalogued=index
        c=index.city
        for field,values in ((self.family,sorted(c.sets)),(self.category,sorted(c.categories)),(self.source,list(index.fingerprints))):
            with QSignalBlocker(field):
                while field.count()>1:field.removeItem(1)
                field.addItems(values)
        self.nav.clear()
        self.panes={}
        def group(text,field,values,expanded=False):
            root=QTreeWidgetItem([text])
            self.nav.addTopLevelItem(root)
            root.setFlags(root.flags() & ~Qt.ItemIsSelectable)
            for s in values:
                it=QTreeWidgetItem([s])
                it.setData(0,Qt.UserRole,(field,s))
                it.setToolTip(0,s)
                root.addChild(it)
                self.panes[field,s]=it
            root.setExpanded(expanded)
        group("My library","scope",("All","Favourites","Recent","In Use","My Prefabs","Recommended","Original review","Unavailable"),True)
        group("Block sets","family",sorted(c.sets),True)
        group("Original maps","source",index.fingerprints)
        group("My collections","tags",sorted({s for v in self.themes.tags.values() for s in v}))
        self.change_source_silently()

    def change_source_silently(self):
        with QSignalBlocker(self.region):
            self.region.clear()
            self.region.addItem("All districts")

    def nav_change(self,item,*_):
        if item and self.nav.hasFocus() and not QApplication.mouseButtons():
            self.navigate(item)

    def navigate(self,item,*_):
        action=item.data(0,Qt.UserRole)
        if not action:return
        field,name=action
        self.reset_filters_now(False)
        target=self.themes.filter if field=="tags" else getattr(self,field)
        with QSignalBlocker(target):target.setCurrentText(name)
        if field=="family" and name=="Empty slots":
            with QSignalBlocker(self.empty):self.empty.setChecked(True)
        self.change_view()
        if field=="source":self.change_source()
        else:self.refresh()

    def reset_filters_now(self,refresh=True):
        self.related=None
        self.delay.stop()
        with ExitStack() as guard:
            for w in (*self.filter_fields(),self.scope,self.scale):
                guard.enter_context(QSignalBlocker(w))
                if isinstance(w,QLineEdit):w.clear()
                elif isinstance(w,QCheckBox):w.setChecked(False)
                else:w.setCurrentIndex(0)
        self.change_source_silently()
        self.sync_pad()
        self.change_view()
        self.retry()
        if refresh:self.refresh()

    def filter_fields(self):
        return (self.query,self.exits,self.level,self.empty,self.every,self.fit_filter,self.fit_side,
                self.family,self.category,self.game,self.source,self.region,self.themes.filter,self.compatible,self.prefer)

    def show_filters(self):
        self.fav_filter.setChecked(self.scope.currentText()=="Favourites")
        self.remember("sort",self.sort.currentIndex())
        active=[]
        for w in (self.scope,self.scale,*self.filter_fields()):
            if isinstance(w,QCheckBox):
                if w.isChecked():active.append((w.text(),partial(w.setChecked,False)))
            elif isinstance(w,QLineEdit):
                if w.text():active.append((w.text(),w.clear))
            elif w.currentIndex()>0:active.append((w.currentText(),partial(w.setCurrentIndex,0)))
        if self.related:active.append((self.related[0],self.unrelate))
        self.more.setText(f"Filters ({len(active)})" if active else "More filters")
        for key,s in (("tags",self.themes.filter),("source",self.source),("family",self.family),("scope",self.scope)):
            if s.currentIndex() or key=="scope":
                with QSignalBlocker(self.nav):self.nav.setCurrentItem(self.panes.get((key,s.currentText())))
                break
        state=tuple(x for x,_ in active)
        if self.result_filter==state:return
        self.result_filter=state
        while self.chip_box.count():
            w=self.chip_box.takeAt(0).widget()
            if w!=self.reset_filters:w.hide();w.deleteLater()
        for i,(name,remove) in enumerate(active):
            chip=self.cmd(self.fontMetrics().elidedText(name,Qt.ElideRight,140)+"  ×",remove)
            chip.setToolTip("Remove "+name)
            chip.setAccessibleName("Remove "+name)
            chip.setMinimumWidth(0)
            self.chip_box.addWidget(chip,i//2,i%2)
        self.chip_box.addWidget(self.reset_filters,len(active)//2,len(active)%2)
        self.chips.setVisible(bool(active))

    def unrelate(self):
        self.related=None
        self.refresh()

    def related_actions(self):
        menu=self.related_menu
        menu.clear()
        ref=self.current_ref
        if not self.index or ref not in self.index.rows:
            menu.addAction("Choose a library design").setEnabled(False)
            return
        c=self.index.city
        card=c.cards[ref]
        def choose(kind):
            self.reset_filters_now(False)
            if kind=="family":self.family.setCurrentText(card[1][0])
            if kind=="similar":
                self.related=("Similar to "+ref,frozenset(r for r,a in c.cards.items()
                    if a[1][0]==card[1][0] and abs(a[5]-card[5])<=12 and set(a[2]) & set(card[2])))
            if kind=="variants":self.related=("Variants of "+ref,frozenset(c.groups[card[4]]))
            if kind=="fits":self.compatible.setChecked(True)
            self.refresh()
        menu.addAction("Show matching set · "+card[1][0],lambda:choose("family"))
        menu.addAction("Similar buildings · set, role and height",lambda:choose("similar"))
        menu.addAction("Original surroundings…",lambda:self.surroundings(ref)).setEnabled(bool(c.regions[ref]))
        menu.addAction("Compatible neighbours · all touching edges",lambda:choose("fits")).setEnabled(bool(self.key))
        menu.addAction("Variants · shared models and materials",lambda:choose("variants")).setEnabled(bool(card[4]))
        menu.addAction("Edit personal collections…",self.themes.confirm)

    def surroundings(self,ref):
        c=self.index.city
        dialog=QDialog(self)
        dialog.setWindowTitle("Original surroundings · "+ref)
        box=QVBoxLayout(dialog)
        choice=select("Original use",[f"{name} · District {num} · Cell {j}" for (name,num),j,t,h in c.regions[ref]])
        box.addWidget(choice)
        box.addWidget(label("North up · select a cell to browse its exact source. This layout does not place an assembly."))
        table=QTableWidget(3,3)
        for header in (table.verticalHeader(),table.horizontalHeader()):
            header.hide()
            header.setSectionResizeMode(QHeaderView.Stretch)
        table.setEditTriggers(QAbstractItemView.NoEditTriggers)
        table.setSelectionMode(QAbstractItemView.SingleSelection)
        box.addWidget(table)
        def show(i):
            table.clearContents()
            for x,z,r,t,h in c.around(ref,i):
                item=QTableWidgetItem(f"{c.cards[r][0]}\n{r} · {t*90}° · {h:+d}")
                item.setData(Qt.UserRole,r)
                table.setItem(z+1,x+1,item)
            table.setCurrentCell(1,1)
        choice.currentIndexChanged.connect(show)
        show(0)
        actions=QDialogButtonBox(QDialogButtonBox.Close)
        actions.addButton("Find source",QDialogButtonBox.AcceptRole)
        actions.accepted.connect(dialog.accept)
        actions.rejected.connect(dialog.reject)
        table.itemDoubleClicked.connect(dialog.accept)
        box.addWidget(actions)
        dialog.resize(QSize(660,390).boundedTo(self.screen().availableGeometry().size()))
        if dialog.exec() and table.currentItem():
            source=table.currentItem().data(Qt.UserRole)
            self.reset_filters_now(False)
            self.empty.setChecked(not self.index.rows[source][2])
            self.query.setText(source)
            self.delay.stop()
            self.refresh()
        dialog.deleteLater()

    def preferred(self):
        c=self.index.city
        refs=[a[0] for a in self.anchors]
        if self.key and occupied(self.h.p,self.key):
            refs.insert(0,recipe(self.h.p,self.key)["source"])
        return {c.cards[ref][1][0] for ref in refs if ref in c.cards}

    def order_rows(self,rows,scope,depth):
        if depth or scope in ("Recent","My Prefabs","Original review"):return rows
        c=self.index.city
        preferred=self.preferred() if self.prefer.isChecked() else set()
        def order(group):
            (ref,t,h),desc=group[0]
            card=c.cards.get(ref,UNKNOWN)
            same=0 if card[1][0] in preferred else 1 if preferred.intersection(card[1]) else 2
            if self.sort.currentIndex()==1:
                name,_,n=ref.partition("/")
                base=(name,int(n) if n.isdecimal() else -1)
            elif self.sort.currentIndex()==2:
                use=next((loc for loc in c.regions[ref] if not self.region.currentIndex() or loc[0][1]==self.region.currentIndex()),None)
                base=use or ((ref,999),999,t,h)
            else:
                base=c.order.get(ref,(-1,ref))
                if scope=="All" and not self.family.currentIndex() and not self.query.text() and not self.category.currentIndex():
                    base=(0 if ref=="Flat/0" else 1 if ref in c.featured else 2,base)
            evidence=() if scope!="Recommended" else ("original" not in desc,"lanes" not in desc,"floor" not in desc,abs(h))
            return evidence,same,base
        return sorted(rows,key=order)

    def gallery_page(self,groups,page,pages):
        self.page_number.setSizePolicy(QSizePolicy.Maximum,QSizePolicy.Preferred)
        self.page_number.setText(f"{page} / {pages}")
        self.pager.setVisible(pages>1)
        self.grid.ticket+=1
        self.starred=set(self.refs("stars"))
        self.star_button.setText("★" if self.current_ref in self.starred else "☆")
        with QSignalBlocker(self.grid):
            self.grid.clear()
            for group in groups:
                (ref,t,h),desc=group[0]
                name=self.index.city.cards.get(ref,(ref,))[0]
                item=QListWidgetItem(name)
                item.setData(Qt.UserRole,(ref,t,h))
                item.setData(Qt.UserRole+1,len(group))
                item.setData(Qt.AccessibleTextRole,f"{name} · {ref} · {t*90}° · {h:+d}")
                item.setToolTip(f"{name} · {ref} · {t*90}° · {h:+d}\n{desc}")
                self.grid.addItem(item)
        self.grid.reflow()
        self.show_filters()
        self.no_results.setVisible(not self.rows)
        self.no_results.setText("" if self.rows else
            "No common pose · clear Compatible only or review the neighbouring edges." if self.compatible.isChecked() else
            "No matches · remove a filter or reset to all designs.")
        if self.scope.currentText()=="Unavailable":
            self.no_results.setText(self.info.text())
        self.variants.hide()
        if self.current_ref:
            for i,group in enumerate(groups):
                for j,(pose,desc) in enumerate(group):
                    if pose[0]==self.current_ref and (not (self.compatible.isChecked() or self.scope.currentText()=="Recommended" or self.sort.currentIndex()==2) or pose[1:]==(self.turn.currentIndex(),self.height.value())):
                        item=self.tree.topLevelItem(i)
                        if j:item=item.child(j-1)
                        with QSignalBlocker(self.tree):self.tree.setCurrentItem(item)
                        self.show_source(item)
                        if not self.scale.currentIndex() and self.scope.currentText()!="My Prefabs":
                            self.grid.item(i).setData(Qt.UserRole,(pose[0],self.turn.currentIndex(),self.height.value()))
                        return

    def pick_variant(self,i):
        if i<0:return
        it=self.tree.topLevelItem(self.variants.itemData(i)[0])
        j=self.variants.itemData(i)[1]
        self.tree.setCurrentItem(it if not j else it.child(j-1))

    def show_source(self,item):
        ref,t,h=item.data(0,Qt.UserRole)
        self.current_ref=ref
        root=item.parent() or item
        i=self.tree.indexOfTopLevelItem(root)
        with QSignalBlocker(self.grid):
            self.grid.setCurrentRow(i)
            shown=self.grid.item(i)
            if shown:
                shown.setData(Qt.UserRole,(ref,t,h))
                shown.setToolTip(f"{shown.text()} · {ref}\n{item.text(1)}")
        with QSignalBlocker(self.variants):
            self.variants.clear()
            for j in range(root.childCount()+1):
                origin=root.child(j-1) if j else root
                code,turn,y=origin.data(0,Qt.UserRole)
                self.variants.addItem(f"{code} · {turn*90}° · {y:+d}  {origin.text(1)}",(i,j))
                if item is origin:self.variants.setCurrentIndex(j)
            self.variants.setVisible(root.childCount()>0)
        self.variants.setToolTip("Exact source · no origin is substituted automatically")
        self.grid.schedule()

    def reset_inspection(self):
        self.current_ref=None
        self.viewer.set_blocks([])
        self.name.setText("Block preview")
        self.info.setText("Choose a source")
        self.metadata.clear()
        self.last_fit="○ Fit unknown · select a block"
        self.fit_state.setText(self.last_fit)
        self.connections.clear()
        with QSignalBlocker(self.tree):self.tree.setCurrentItem(None)
        with QSignalBlocker(self.grid):self.grid.setCurrentRow(-1)
        self.variants.hide()

    def describe(self,ref,t,h,notes=()):
        c=self.index.city if self.index else None
        self.current_ref=ref
        current=self.grid.currentItem()
        if current and current.data(Qt.UserRole)[0]!=ref and not self.scale.currentIndex() and self.scope.currentText()!="My Prefabs":
            with QSignalBlocker(self.grid):self.grid.setCurrentRow(-1)
            with QSignalBlocker(self.tree):self.tree.setCurrentItem(None)
            self.variants.hide()
        card=c.cards.get(ref,UNKNOWN) if c else UNKNOWN
        self.name.setText(f"{card[0]}  ·  {ref}")
        self.star_button.setText("★" if ref in self.starred else "☆")
        if c and ref in self.index.rows:
            key,n,num,lights,tags,sides=self.index.rows[ref]
            exits=" ".join(SIDES[(i+t)%4] for i,edge in enumerate(sides) if edge[1])
            self.metadata.setText(f"{' · '.join(card[1])}\n{', '.join(card[2])} · {card[-1]}\n"
                f"{counted(n,'original use')} · {counted(num,'model')} · {counted(lights,'light')}\n{tags}\n"
                f"Design {key[:16]} · {counted(len(self.index.groups[key]),'origin')}\n"
                f"Family {card[4] or 'unassigned'} · {card[5]} steps tall · stock shape and materials")
        else:
            exits=""
            self.metadata.setText("Synthetic starter" if ref=="Flat/0" else "Waiting for catalogue")
        if self.design and not self.browsing and self.design.get("patches"):
            exits=" ".join(SIDES[(i+t)%4] for i,edge in enumerate(edges(roads(expand(self.design)))) if edge[1])
        if self.browsing or not self.key:
            state="○ Fit unknown · select a target in Plan"
        elif self.conflicts:
            state="× Conflict · lane ends differ. Rotate or inspect connections."
        elif any("Step at" in n or "Pavement changes" in n for n in notes):
            state="△ Warning · check floor or pavement changes"
        elif not self.anchors or self.assembly:
            state="○ Fit unknown · inspect the footprint and clearance"
        else:
            state="✓ Edges match · clearance unchecked"
        self.last_fit=state
        self.fit_state.setText(state)
        self.fit_state.setToolTip("\n".join(notes) or state)
        self.fit_state.setStyleSheet("color:"+ (self.h.theme.warning if state[0] in "×△" else self.h.theme.category))
        self.connections.setText(f"Exits  {exits or '—'}   ·   {t*90}°   /   Y {h*2048:+,}")
        current=self.grid.currentItem()
        if current and current.data(Qt.UserRole)[0]==ref:
            current.setData(Qt.UserRole,(ref,t,h))
            self.grid.schedule()
        self.update_footer()

    def update_footer(self):
        if not hasattr(self,"footer"):return
        tab=self.tabs.currentIndex()
        current=min(tab,3)
        self.task_choice.setCurrentIndex(current)
        obj=self.h.scope=="Objects"
        for i,button in enumerate(self.header_buttons):button.setChecked(i==current and not obj)
        self.objects.setChecked(obj)
        browse=self.browsing or obj
        self.scope_name.setText("Browse only" if browse else self.h.scope)
        ready=bool(self.current_ref if browse else self.design)
        for control in (self.view_controls,self.pose_bar,self.star_button,self.inspect_actions,self.find_bar):
            control.setEnabled(ready)
        self.drag_grip.setVisible(ready and not self.scale.currentIndex() and self.scope.currentText()!="My Prefabs")
        self.inspect_actions.layout().itemAt(1).widget().setEnabled(bool(self.key and not browse))
        self.next_button.setEnabled(not browse)
        self.nearby.setEnabled(ready and not browse)
        self.flip.setVisible(tab==0 and self.width()<max(640,32*self.fontMetrics().height()) and self.size().height()<540)
        self.street.bar.setVisible(tab==4)
        self.street.accept.setVisible(tab==4)
        self.street.cancel.setVisible(tab==4)
        self.back_to_blocks.setVisible(tab in (1,2,3))
        self.apply_stroke.setVisible(tab==2)
        self.apply_stroke.setEnabled(self.stroke_token is not None)
        self.cancel_stroke.setVisible(tab==2 and bool(self.path))
        small=self.width()<max(470,self.fontMetrics().height()*25)
        self.after.setVisible(tab==0 and not small)
        self.after_menu.setVisible(tab==0 and small)
        self.reason.setVisible(tab!=0 or not small)
        self.copy_options.setVisible(bool(self.link or self.assembly))
        self.link_status.setText(f"{len(self.assembly['members'])} cells · pivot {self.key}" if self.assembly else "Off keeps the prefab link")
        self.cancel_button.setVisible(tab==0)
        replace=bool(self.pending and self.key and (occupied(self.h.p,self.key) or
                     self.assembly and any(occupied(self.h.p,key) for key in self.ghosts)))
        self.use.setVisible(tab==0 and not replace)
        self.replace.setVisible(tab==0 and replace)
        why=("Choose a library block" if browse and not ready else
             "Use as brush to begin" if browse else
             "Stop Play to edit" if self.h.running else
             "Show and unlock Terrain" if self.h.locked["Terrain"] or not self.h.visible["Terrain"] else
             "Resolve the script draft" if self.h.script.document().isModified() else
             "Pick a target in Plan" if not self.key else
             "Choose a design" if not self.design else "")
        for b in (self.use,self.replace):
            b.setEnabled(not why)
            b.setToolTip(why or ("Review occupied cells and local edits" if replace else "Apply to the selected cell"))
        editing=not self.pending and self.key and occupied(self.h.p,self.key)
        self.use.setText("Apply changes" if editing else "Place block")
        reason=why or ("Review replacement" if replace else "Preview only" if self.pending else "Selected cell")
        if tab==1:reason="Contents · edits apply directly · Ctrl+Z undoes"
        elif tab==2:reason="Review the stroke" if self.stroke_token is not None else "Pin points and preview the stroke first"
        elif tab==3:reason="Check each edge · samples cover straight travel only"
        elif tab==4:reason="Review the route" if self.street.routes.active else "Choose a side and a checked block"
        if self.key and not obj and tab!=3:
            region,x,z=position(self.h.p,self.key)
            self.breadcrumb.setText(f"{self.key}   ·   X {x}   Row {z}   ·   "+("Occupied" if occupied(self.h.p,self.key) else "Empty")+
                                    ("   /   Preview" if self.pending else ""))
        elif not self.key or obj:
            self.breadcrumb.setText("Drag a design into Plan" if browse else "No cell selected")
        if tab in (1,2,4):
            self.fit_state.setText("Edit the selected components" if tab==1 else "Review the footprint" if tab==2 else
                                   "Route preview" if self.street.routes.active else "Inspect a neighbouring cell")
        if tab==0:
            self.fit_state.setVisible(True)
            self.fit_state.setText(why if small and why else "Select a block to inspect" if browse and not ready else self.last_fit or "Choose a source")
        elif tab==3:self.fit_state.setText("Compare floor, deck and traffic lanes")
        self.reason.setText(reason)
        self.reason.setToolTip(reason)
