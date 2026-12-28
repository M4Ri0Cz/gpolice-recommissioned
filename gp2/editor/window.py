"""GPed's desktop authoring window. Native playtests run in owned child processes."""
from copy import deepcopy
import json
import math
import os
from pathlib import Path
import signal
import struct
import subprocess
import sys
import tempfile
import recovery
import graphics
import map_library
import players
from gi.repository import GLib
from widgets import *
from canvas import colour,text_at,PALETTE
from media import ROOT, kit
from project import load,save,entities,source,validate
from custom_maps import custom_folder, require_games
from terrain import location,districts
from mission import parse, statement
from orbital import compounds

from workspace import Workspace, LAYERS

from authoring import Authoring


class Studio(Authoring, Gtk.Window):
    @property
    def axis_mode(self):return self.axis.get_active()

    def __init__(self,p,path=None):
        super().__init__(title="GPed");ui.install();ui.fit(self,1370,840)
        self.p=p;self.path=path;self.campaign_slot=map_library.slot(path);self.saved=deepcopy(p);self.k=source(p)
        self.history=[];self.future=[];self.selected="player";self.selection=("player",);self.region_id=0
        self.tool="Select";self.snap=2048;self.grid_on=True;self.labels_on=True;self.include_donors=False
        self.visible=dict.fromkeys(LAYERS,True);self.locked=dict.fromkeys(LAYERS,False)
        self.asset=None;self.actor=None;self.actor_ref=None;self.child=None;self.run_dir=None;self.refreshing=False
        self.debug=None
        self.diagnostic=players.Diagnostic()
        self.opened=players.origin(path)
        self.graphics=graphics.read()
        self.recovery=recovery.Recovery()
        from playview import PlayView
        self.root_stack=Gtk.Stack();self.add(self.root_stack)
        outer=box(True,0);self.root_stack.add_named(outer,"editor")
        self.playview=PlayView(self);self.root_stack.add_named(self.playview,"test")
        self.root_stack.set_visible_child_name("editor");self.restart_requested=False
        self.browsers = {}
        self.workspace=Workspace(self,outer)
        self.recover_button.set_sensitive(bool(recovery.available()))
        self.connect("key-press-event",self.key);self.connect("delete-event",self.closing)
        self.connect("destroy",lambda *_:Gtk.main_quit() if Gtk.main_level() else None)
        self.connect("notify::scale-factor",lambda *_:self.scale_changed())
        self.workarea=None
        self.connect("configure-event",self.monitor_changed)
        self.reset_view()
    def monitor_changed(self,*_):
        bounds=ui.area(self)
        current=bounds.x,bounds.y,bounds.width,bounds.height
        if current!=self.workarea:
            self.workarea=current
            width,height=self.get_size()
            if bounds.width>0 and bounds.height>0 and (width>bounds.width or height>bounds.height):
                self.resize(min(width,bounds.width),min(height,bounds.height))
        return False
    def scale_changed(self):
        self.queue_resize();self.workspace.redraw()
        if self.playview.window:self.playview.resize()
    def graphics_settings(self):
        from graphics_ui import configure
        configure(self)
    def custom_library(self):
        if self.child:
            self.notice("Stop the current playtest before changing maps.")
            return
        from custom_browser import choose
        try:
            selection = choose(self)
            if selection and self.discard():
                project, path, play = selection
                self.install(project, path)
                if play:self.play()
        except (ValueError, OSError) as exc:self.error(exc)
    def editor_display(self):
        d=dialog("Editor display",self,410,180)
        body=pad(dialog_body(d),14);pack(body,label("Interface scale"))
        mode=pack(body,combo(ui.OPTIONS,ui.OPTIONS.index(ui.setting)))
        pack(body,label("Auto follows the desktop font. Percentages use a 14-pixel base at 100%."))
        d.add_button("Apply",Gtk.ResponseType.OK);d.show_all()
        if d.run()==Gtk.ResponseType.OK:
            try:ui.save(mode.get_active_text());self.scale_changed()
            except (OSError,ValueError) as exc:self.error(exc)
        d.destroy()
    def notice(self,s):self.status.set_text(s)
    def error(self,e):
        self.notice(str(e))
        d=Gtk.MessageDialog(transient_for=self,modal=True,message_type=Gtk.MessageType.ERROR,buttons=Gtk.ButtonsType.CLOSE,text="GPed")
        d.format_secondary_text(str(e));d.run();d.destroy()
    def reset_view(self):
        self.close_browsers()
        self.donors.set_no_show_all(True)
        self.donors.set_visible(self.p["version"]==1)
        self.k=source(self.p);self.regions=districts(self.k,self.p);self.selected="player";self.selection=("player",);self.asset=None;self.actor=None;self.actor_ref=None
        self.syncing_regions=True
        self.region_choice.remove_all()
        for i,r in enumerate(self.regions):
            name=self.p["districts"][i]["name"] if "districts" in self.p else f"Dome {i+1}"
            self.region_choice.append_text(f"{name}   ·   {r.columns} × {r.rows}")
        if not self.regions:self.region_choice.append_text("Orbital space")
        player=entities(self.p)["player"];where=location(self.regions,player["x"],player["z"])
        self.region_id=where[0] if where else 0;self.region_choice.set_active(self.region_id)
        self.syncing_regions=False
        self.set_tool("Select");self.refresh();self.map.fit()
        self.perspective.frame("player")
        for view in self.elevations.values():view.pending_fit=True
        self.notice("Drag an object to move it. Middle-drag to pan. Scroll to zoom.")
    def switch_view(self):
        active=self.workspace.active
        if self.workspace.mode=="Single" and active in ("plan","3d"):
            target="3d" if active=="plan" else "plan"
        else:
            names=self.workspace.visible_keys()
            if len(names)==1:names=tuple(self.workspace.views)
            target=names[(names.index(active)+1)%len(names)]
        self.workspace.show_view(target)
    def draw_overlay(self,w,cr):
        if self.perspective.failure or self.perspective.get_error():
            text_at(cr,15,25,str(self.perspective.failure or self.perspective.get_error()),13,"#f5b785");return
        width,height=w.get_allocated_width(),w.get_allocated_height()
        text_at(cr,8,17,self.perspective.live.status,12,"#9be6dd")
        labels=[]
        for x,y,key,_ in getattr(self.perspective,"pick",()):
            if not (0<x<width and 0<y<height and key in self.scene):continue
            obj=self.scene[key]
            col=PALETTE[obj.get("kind","prop")]
            selected=key in self.selection
            colour(cr,col);cr.new_path();cr.set_line_width(1.6*ui.factor);cr.arc(x,y,ui.size(7 if selected else 3),0,math.tau);cr.stroke()
            if selected or (self.labels_on and any(key in self.p.get(table,{}) for table in ("objects","props","lamps","orbitals"))):
                labels.append((selected,obj["name"],x,y,col))
        occupied=[]
        for selected,name,x,y,col in sorted(labels,key=lambda row:not row[0]):
            cr.set_font_size(ui.size(11))
            sw=cr.text_extents(name).width+ui.size(12)
            left=max(0,min(x+ui.size(10),width-sw))
            top=max(0,min(y-ui.size(13),height-ui.size(18)))
            if not selected and any(abs(top-t)<ui.size(17) and left<r and left+sw>l for l,t,r in occupied):continue
            occupied.append((left,top,left+sw))
            colour(cr,"#13212c",.9);cr.rectangle(left,top,sw,ui.size(17));cr.fill()
            text_at(cr,left+ui.size(4),top+ui.size(12),name,ui.size(11),col,selected)
    def region_changed(self,w):
        if w.get_active()<0:return
        self.region_id=w.get_active()
        if hasattr(self,"scene") and not getattr(self,"syncing_regions",False):
            self.refresh();self.map.fit()
            for view in self.elevations.values():view.pending_fit=True;view.queue_draw()
    def layer_toggle(self,name,val,lock):
        (self.locked if lock else self.visible)[name]=val;self.refresh()
    def toggle_donors(self,val):
        self.include_donors=val;self.refresh()
    def view_option(self,key,val):
        setattr(self,key,val);self.workspace.redraw()
    def refresh(self):
        self.diagnostic.clear()
        for view in self.elevations.values():
            if view.drag:view.cancel()
        self.rebuild_scene()
        self.undo_btn.set_sensitive(bool(self.history));self.redo_btn.set_sensitive(bool(self.future))
        self.selection=tuple(k for k in self.selection if k in self.scene and self.shown(self.scene[k]))
        self.selected=self.selection[-1] if self.selection else None
        map_title = self.p["title"] + ("  •" if self.p != self.saved else "")
        self.map_title.set_text(map_title)
        self.map_title.set_tooltip_text(map_title)
        self.play_btn.set_tooltip_text(players.NAMES[players.target(self.p)]+" · "+self.p["title"])
        self.set_title(f'{self.p["title"]} — GPed')
        self.refresh_list();self.inspector();self.workspace.update()
        for browser in self.browsers.values():
            if browser.scope.get_active_text() == "Used in map":
                browser.refresh()
    def refresh_list(self):
        self.refreshing=True;self.list_store.clear();query=self.search.get_text().strip().lower()
        for key,o in self.scene.items():
            if not self.shown(o) or query not in (o["name"]+" "+key).lower():continue
            it=self.list_store.append([key,o["name"]])
            if key in self.selection:self.list.get_selection().select_iter(it)
        self.refreshing=False
    def list_select(self,*_):
        if not self.refreshing:
            model,paths=self.list.get_selection().get_selected_rows()
            self.select_many([model[path][0] for path in paths],False)
    def select(self,key,sync=True):
        self.select_many([key] if key else [],sync)
    def select_many(self,keys,sync=True):
        self.selection=tuple(dict.fromkeys(k for k in keys if k in self.scene))
        self.selected=self.selection[-1] if self.selection else None
        if sync:self.refresh_list()
        self.inspector();self.workspace.selection_changed()
    def focus(self):
        o=self.scene.get(self.selected)
        self.perspective.frame(self.selected)
        if o:
            self.map.pending_fit=False
            self.map.cx=o["x"];self.map.cz=o["z"];self.map.zoom=max(self.map.zoom,.003);self.map.queue_draw()
            for view in self.elevations.values():view.frame(o)
    def frame_reference(self,key):
        o=entities(self.p).get(key)
        if not o:return
        if key not in self.scene:self.donors.set_active(True)
        where=location(self.regions,o["x"],o["z"])
        if where:self.region_choice.set_active(where[0])
        self.layer_eye[self.layer(o)].set_active(True)
        self.search.set_text("");self.select(key);self.focus()
    def recover(self):
        files=recovery.available()
        if not files:self.recover_button.set_sensitive(False);return
        d=dialog("Recover unsaved map",self,560,240)
        titles=[]
        for path in files:
            try:titles.append(json.loads(path.read_text())["title"])
            except (ValueError,KeyError,OSError):titles.append("Unreadable map")
        from datetime import datetime
        choices=pack(dialog_body(d),combo([f"{title}  ·  {datetime.fromtimestamp(f.stat().st_mtime):%d %b %H:%M}"
                                            for title,f in zip(titles,files)]))
        d.add_button("Recover",Gtk.ResponseType.OK);d.show_all()
        answer=d.run();path=files[choices.get_active()];d.destroy()
        if answer!=Gtk.ResponseType.OK or not self.discard():return
        try:
            claim=recovery.Recovery.claim(path)
            try:p=load(path)
            except Exception:
                claim.lock.close();raise
            self.install(p,None);self.recovery=claim;self.saved=None;self.refresh()
            self.notice("Recovered unsaved edits. Save as to choose the project location.")
        except (OSError,ValueError) as exc:self.error(exc)
    def set_tool(self,name):
        self.tool=name;self.switching_tool=True
        for n,b in self.tools.items():
            if b.get_active()!=(n==name):
                b.set_active(n==name)
        self.switching_tool=False
        if hasattr(self,"scene"):self.inspector();self.map.queue_draw()
    def close_browsers(self):
        for browser in self.browsers.values():
            browser.dispose()
        self.browsers.clear()

    def browse(self, mode, target=None):
        from gtk_assets import Browser

        key = "SHP" if mode == "Replace" else mode
        browser = self.browsers.get(key)
        if browser and (browser.mode, browser.target) != (mode, target):
            browser.dispose()
            browser = None
        if not browser:
            browser = self.browsers[key] = Browser(self, mode, target)
        else:
            browser.refresh()
        browser.present()
        return browser

    def choose_asset(self):
        return self.browse("SHP")

    def choose_actor(self):
        return self.browse("actor")

    def campaign_actor(self):
        # The original kit picker also exposes non-transferable campaign roles.
        from actors import mapping, link_actor
        from assets import AssetBank
        from media import media_key
        d = dialog("Choose actor template",self,590,520)
        body = pad(dialog_body(d),12)
        source = pack(body,combo(["Target kit","Other game"]))
        category = pack(body,combo(["Story","Bonus"]))
        number = pack(body,Gtk.SpinButton.new_with_range(1,35,1))
        number.set_value(1)
        view,store = listview()
        pack(body,scrolled(view,320,210),True)
        info = pack(body,label(""))
        use = d.add_button("Use actor",Gtk.ResponseType.OK)
        current = {}
        def inspect(*_):
            use.set_sensitive(False)
            current.clear()
            item = selected(view)
            if not item:return
            if source.get_active()==0:
                current.update(template=int(item), ref=None)
                info.set_text("Movement, weapons and audio use this target template.")
            else:
                try:
                    target = mapping(self.k,item)
                    link_actor(AssetBank(self.k),item,target)
                except (ValueError,KeyError,IndexError,OSError,struct.error) as exc:
                    info.set_text(str(exc) or type(exc).__name__);return
                current.update(template=target,ref=item)
                info.set_text(f"Target aircraft obj{target} supplies AI, weapons, effects and sound bank.")
            use.set_sensitive(True)
        def populate(*_):
            foreign = source.get_active()==1
            game = ("gp1" if self.k.game=="gp2" else "gp2") if foreign else self.k.game
            category.set_sensitive(foreign and game=="gp2")
            number.set_sensitive(foreign)
            mode = "bonus" if game=="gp2" and category.get_active()==1 else "story"
            # Clamping the kit number emits value-changed. Block it so one
            # change does not list every actor twice.
            number.handler_block(number_changed)
            try:number.set_range(1,35 if game=="gp1" else 15 if mode=="bonus" else 30)
            finally:number.handler_unblock(number_changed)
            store.clear();info.set_text("");use.set_sensitive(False)
            try:
                donor = kit(game,number.get_value_as_int(),mode) if foreign else self.k
                for key,o in donor.entities.items():
                    if o["kind"]=="actor":
                        ref = media_key(donor)+"/"+key if foreign else str(o["template"])
                        store.append([ref,key+"  ·  "+o["name"]])
            except (OSError,ValueError) as exc:info.set_text(str(exc))
        source.connect("changed",populate);category.connect("changed",populate)
        number_changed=number.connect("value-changed",populate)
        view.get_selection().connect("changed",inspect)
        populate();d.show_all()
        if d.run()==Gtk.ResponseType.OK and current:
            self.actor,self.actor_ref=current["template"],current["ref"]
        d.destroy();self.inspector()
    def import_group(self):
        path=self.choose_file(False)
        if not path:return
        try:donor=load(path)
        except (ValueError,OSError) as exc:self.error(exc);return
        names=sorted(donor.get("placement_groups",{}))
        if not names:self.notice("The selected map has no saved placement groups.");return
        d=dialog("Import placement group",self,480,220)
        body=pad(dialog_body(d),12)
        choices=pack(body,combo(names))
        pack(body,label("Place the first member at the selected object or player start. Other members keep their relative positions."))
        d.add_button("Place group",Gtk.ResponseType.OK);d.show_all()
        reply=d.run();name=choices.get_active_text();d.destroy()
        if reply==Gtk.ResponseType.OK:self.place_group(donor,name)
    def spin(self,parent,name,value,lo,hi,step=1):
        row=pack(parent,box());pack(row,label(name),True);w=Gtk.SpinButton.new_with_range(lo,hi,step);w.set_value(value);w.set_width_chars(8);pack(row,w);return w
    def inspector(self):
        for c in self.ins.get_children():c.destroy()
        i=self.ins;pack(i,label("Inspector","subheading"))
        if self.tool=="Paint" and self.k.grid:
            self.paint_scale=getattr(self,"paint_scale",0)
            scale=pack(i,combo(["City block · 131072","Sub-block · 32768","Pavement · 16384"],self.paint_scale))
            def level(w):
                self.paint_scale=w.get_active();self.inspector();self.map.queue_draw()
            scale.connect("changed",level)
            preview=Gtk.DrawingArea()
            if self.paint_scale==0:
                ui.request(preview,-1,140);pack(i,preview)
                def draw(w,cr):
                    from canvas import tile_image
                    size=min(w.get_allocated_width(),w.get_allocated_height())
                    cr.translate((w.get_allocated_width()-size)/2,0);cr.scale(size/256,size/256)
                    cr.translate(128,128);cr.rotate(self.turn*math.pi/2);cr.set_source_surface(tile_image(self.k,self.brush),-128,-128);cr.paint()
                preview.connect("draw",draw)
            attr=("brush","medium","fine")[self.paint_scale]
            hi=(self.k.block_count,self.k.grid[17] or 256,self.k.grid[19] or 256)[self.paint_scale]-1
            controls=[(("Block","Sub-block","Pavement")[self.paint_scale],attr,0,hi),("Quarter turns","turn",0,3)]
            if self.paint_scale<2:controls.append(("Height steps","rise",-32,31))
            else:controls.extend([("Upper road code","over",0,63),("Upper turns","over_turn",0,3),("Upper height","over_height",0,63)])
            for name,field,lo,hi in controls:
                val=max(lo,min(hi,getattr(self,field,0)));setattr(self,field,val)
                w=self.spin(i,name,val,lo,hi)
                w.connect("value-changed",lambda w,a=field:(setattr(self,a,w.get_value_as_int()),self.map.queue_draw(),preview.queue_draw()))
            pack(i,label(("Stamp the complete block, including buildings, roads and lights.",
                          "Replace one of the 16 sub-blocks in this block. Each height step is 2,048 units.",
                          "Replace one pavement tile. Upper road code 0 clears its overhead route.")[self.paint_scale]))
            if self.paint_scale==0:pack(i,button("Browse blocks…",self.blocks))
        elif self.tool in ("Scenery","Actor","Waypoint","Lamp"):
            if self.tool=="Scenery":
                pack(i,label(self.asset or "Choose a model from either game."))
                pack(i,button("Browse scenery…",self.choose_asset))
                if self.asset:
                    pack(i,button("View in 3D…",lambda:view_model(self,self.asset)))
            elif self.tool=="Actor":
                pack(i,label(self.actor_ref or "Template "+str(self.actor) if self.actor is not None else "Choose a vehicle or mission actor."))
                pack(i,button("Browse actors…",self.choose_actor))
            w=self.spin(i,"Altitude",getattr(self,"place_y",2048),-8388607,8388607,256)
            self.place_y=w.get_value_as_int();w.connect("value-changed",lambda w:setattr(self,"place_y",w.get_value_as_int()))
            pack(i,label(f"Click the map to place a {self.tool.lower()}."))
        elif len(self.selection)>1:
            pack(i,label(f"{len(self.selection)} objects selected","subheading"))
            offsets=[self.spin(i,f"Move {axis}",0,-8388607,8388607) for axis in "XYZ"]
            pack(i,button("Apply offsets",lambda:self.translate(*(w.get_value_as_int() for w in offsets))))
            pack(i,button("Duplicate selection",self.duplicate))
            group=pack(i,Gtk.Entry());group.set_placeholder_text("Placement group name")
            def remember():
                name=group.get_text().strip()
                if name in self.p.get("placement_groups",{}):self.notice("Choose a new placement group name.");return
                self.change(lambda p:p.setdefault("placement_groups",{}).update({name:list(self.selection)}))
            pack(i,button("Save placement group",remember))
        elif self.selected in self.scene:
            key=self.selected;o=self.scene[key]
            pack(i,label(self.layer(o),"eyebrow"));pack(i,label(o["name"],"itemname"));pack(i,label(key,"coords"))
            fields={}
            if not key.startswith("@"):
                ent=Gtk.Entry();ent.set_text(o["name"]);pack(i,ent);fields["name"]=ent
            for f,n in (("x","X"),("y","Altitude"),("z","Z"),("yaw","Heading °")):
                value=o[f] if f!="yaw" else round(o[f]*360/65536,2)
                w=self.spin(i,n,value,0 if f=="yaw" else -8388607,359.99 if f=="yaw" else 8388607,.01 if f=="yaw" else 1);fields[f]=w
            if key in compounds(self.k):
                for f in ("pitch","roll"):fields[f]=self.spin(i,f.title()+" °",o[f]*360/65536,0,359.99,.01)
            if key in self.p.get("lamps",{}):
                fields["radius"]=self.spin(i,"Radius",o["radius"],1,65535)
                fields["colour"]=self.spin(i,"RGB555",o["colour"],0,32767)
            if key.startswith("@"):
                fields["dest"]=self.spin(i,"Dome index",o["dest"],0,len(self.regions)-1)
                fields["width"]=self.spin(i,"Width code",o["width"],0,255)
            def commit():
                vals={f:(w.get_text() if f=="name" else round(w.get_value()*65536/360)%65536 if f in ("yaw","pitch","roll") else w.get_value_as_int()) for f,w in fields.items()}
                self.change(lambda p:self.edit_object(p,key,vals))
            apply=pack(i,button("Apply properties",commit));apply.set_sensitive(not self.locked[self.layer(o)])
            if self.selected in self.p["props"]:
                pack(i,label(o["asset"],"coords"))
                pack(i,button("View in 3D…",lambda:view_model(self,o["asset"])))
                pack(i,button("Replace model…",self.replace_prop))
            pack(i,button("Frame selection",self.focus))
            if o.get("kind") not in ("gate","player","compound"):
                pack(i,button("Duplicate",self.duplicate))
                if key not in self.k.entities:pack(i,button("Delete",self.delete))
            if o.get("kind") in ("player","actor") and self.p["logic"]=="custom":
                pack(i,button("Set navigation target…",lambda:self.link(key)))
        else:pack(i,label("Select an object to edit its placement and properties."))
        if self.selected in self.scene:
            pack(i,button("Find script uses",lambda:script_dialog(self,reference=self.selected)))
        self.ins.show_all()
    def recall_group(self):
        keys=self.p.get("placement_groups",{}).get(self.workspace.groups.get_active_text(),[])
        if not keys:return
        if any(k in self.k.entities and k not in self.scene for k in keys):self.donors.set_active(True)
        first=self.scene[keys[0]];where=location(self.regions,first["x"],first["z"])
        if where:self.region_choice.set_active(where[0])
        for layer in {self.layer(self.scene[k]) for k in keys}:self.layer_eye[layer].set_active(True)
        self.select_many(keys);self.focus()
    def player_choices(self,menu):
        for item in menu.get_children():
            menu.remove(item)
        choices=self.diagnostic.choices(self.p,self.opened,bool(self.child))
        def note(text):
            item=Gtk.MenuItem(label=text)
            item.set_sensitive(False)
            menu.append(item)
        note(players.NAMES[players.target(self.p)]+" · "+self.p["title"])
        chosen=self.diagnostic.pin[0] if self.diagnostic.pin else None
        for role,name,enabled,tip in choices:
            item=Gtk.CheckMenuItem(label=name)
            item.set_active(chosen==role)
            item.set_sensitive(enabled)
            item.set_tooltip_text(tip)
            item.connect("activate",lambda _,key=role:self.choose_player(key))
            menu.append(item)
        note("Next attempt only" if any(row[2] for row in choices[1:]) else choices[1][3])
        menu.show_all()

    def debugger(self):
        from play_debug import show
        show(self)
    def libraries(self):
        from libraries import configure
        if configure(self):self.notice("Library locations saved. Reopen GPed to load them.")
    def link(self,key):
        d=dialog("Navigation target",self,380,200);content=pad(dialog_body(d),12)
        candidates=[(k,o) for k,o in entities(self.p).items() if k!=key]
        c=pack(content,combo([f'{o["name"]}  ·  {k}' for k,o in candidates]))
        pack(content,label("Issue this navigation order at mission start. Later events can change it."))
        d.add_button("Set target",Gtk.ResponseType.OK);d.show_all()
        if d.run()==Gtk.ResponseType.OK and c.get_active()>=0:
            dest=candidates[c.get_active()][0]
            def update(p):
                lines=p["script"].splitlines();start=False;replacement=f"  Move {key} {dest}"
                for i,line in enumerate(lines):
                    words=statement(line)
                    if words==["start"]:start=True
                    if words[:1]==["when"]:start=False
                    if start and words[:2]==["navigate",key]:lines[i]=replacement;p["script"]="\n".join(lines)+"\n";return
                p["script"]=self.at_start(p["script"],replacement.strip())
            self.change(update)
        d.destroy()
    def replace_prop(self):
        if self.locked["Scenery"]:return
        return self.browse("Replace", self.selected)
    def material(self):
        slot = MaterialChooser(self).run()
        if slot is not None:
            return self.browse("TEX", slot)

    def blocks(self):
        from canvas import tile_image
        d=dialog("Terrain blocks",self,700,490);flow=Gtk.FlowBox();flow.set_max_children_per_line(8)
        flow.set_selection_mode(Gtk.SelectionMode.NONE)
        for idx in range(self.k.block_count):
            b=Gtk.Button();body=box(True,0);canvas=Gtk.DrawingArea();ui.request(canvas,64,64)
            def draw(w,cr,n=idx):
                side=min(w.get_allocated_width(),w.get_allocated_height())/256
                cr.scale(side,side);cr.set_source_surface(tile_image(self.k,n));cr.paint()
            canvas.connect("draw",draw);pack(body,canvas);pack(body,label(f"Block {idx}"));b.add(body)
            b.connect("clicked",lambda w,n=idx:(setattr(self,"brush",n),d.response(Gtk.ResponseType.OK)))
            flow.add(b)
        pack(d.get_content_area(),scrolled(flow),True);d.show_all();d.run();d.destroy();self.inspector()
    def sync_regions(self,idx):
        self.syncing_regions=True
        self.regions=districts(self.k,self.p);self.region_choice.remove_all()
        for n,r in enumerate(self.regions):
            name=self.p["districts"][n]["name"] if "districts" in self.p else f"Dome {n+1}"
            self.region_choice.append_text(f"{name}   ·   {r.columns} × {r.rows}")
        if not self.regions:self.region_choice.append_text("Orbital space")
        self.region_id=min(idx,max(0,len(self.regions)-1));self.region_choice.set_active(self.region_id)
        self.syncing_regions=False
    def orbital_sectors(self):
        from orbital import layout, sky_kits
        rows = deepcopy(layout(self.k, self.p))
        kits = sky_kits()
        names = list(kits)
        labels = [f"{k.category.title()} {k.number} · {k.route.title}" for k in kits.values()]
        d = dialog("Orbital sectors", self, 530, 500)
        body = pad(dialog_body(d), 14)
        choice = pack(body, combo([f"Sector {i+1}" for i in range(len(rows))] + ["New sector…"]))
        fields = {a:self.spin(body, "Centre " + a.upper(), 0, -8388607, 8388607) for a in "xyz"}
        fields["radius"] = self.spin(body, "Sector radius (axis half-extent)", 100000, 1, 8388607)
        from space_assets import orbital_radius
        reach=pack(body,label(""))
        def show_reach(widget):
            reach.set_text(f"Flight and collision radius  {orbital_radius(widget.get_value_as_int()):,}")
        fields["radius"].connect("value-changed",show_reach)
        show_reach(fields["radius"])
        pack(body, label("Sky background"))
        sky = pack(body, combo(labels))
        pack(body, label("Star catalogue · orbital backgrounds share 371 stars"))
        stars = pack(body, combo(labels))
        remove = d.add_button("Remove sector", 2)
        apply = d.add_button("Apply", Gtk.ResponseType.OK)
        def populate(*_):
            i = choice.get_active()
            new = i == len(rows)
            row = dict(rows[0], **{a:self.scene["player"][a] for a in "xyz"}, radius=100000) if new else rows[i]
            for a, widget in fields.items():
                widget.set_value(row[a])
            sky.set_active(names.index(row["background"]))
            stars.set_active(names.index(row["stars"]))
            remove.set_sensitive(not new and len(rows)>1)
            apply.set_label("Add sector" if new else "Apply")
            feedback.set_text("")
        feedback = pack(body,label(""))
        choice.connect("changed",populate)
        populate()
        d.show_all()
        while True:
            answer = d.run()
            if answer not in (2,Gtk.ResponseType.OK):
                break
            edited = deepcopy(rows)
            i = choice.get_active()
            if answer == 2:
                del edited[i]
            else:
                row = {a:w.get_value_as_int() for a,w in fields.items()}
                row.update(source=rows[i]["source"] if i<len(rows) else None,
                           background=names[sky.get_active()],stars=names[stars.get_active()])
                edited[i:i+1] = [row]
            candidate = dict(self.p, sectors=edited)
            try:
                validate(candidate)
            except ValueError as exc:
                feedback.set_text(str(exc))
                continue
            self.change(lambda p:p.update(sectors=edited))
            break
        d.destroy()

    def domes(self):
        from districts import add_dome,connect
        d=dialog("Domes and gates",self,450,400);b=pad(dialog_body(d),14);b.set_spacing(8)
        pack(b,label("New dome","subheading"))
        name=pack(b,Gtk.Entry());name.set_text(f"Dome {len(self.regions)+1}")
        width=self.spin(b,"Columns",6,3,32);height=self.spin(b,"Rows",6,3,32)
        tile=self.spin(b,"Initial block",0,0,self.k.block_count-1)
        ceiling=self.spin(b,"Ceiling",196608,8192,500000,2048)
        pack(b,label("Place against current dome"))
        site=pack(b,combo(["North wall","East wall","South wall","West wall"],1))
        pack(b,button("Add dome",lambda:d.response(1)))
        pack(b,label(f"Connect dome {self.region_id+1}","subheading"))
        dest=pack(b,combo([f"Dome {n+1}" for n in range(len(self.regions))],(self.region_id+1)%len(self.regions)))
        wall=pack(b,combo(["North wall","East wall","South wall","West wall"]))
        h=self.spin(b,"Gate altitude",10240,0,196608,2048)
        connectbtn=pack(b,button("Create two-way gate",lambda:d.response(2)));connectbtn.set_sensitive(len(self.regions)>1)
        d.show_all();result=d.run()
        if result==1:
            target=len(self.regions)
            if self.change(lambda p:add_dome(p,self.k,name.get_text(),width.get_value_as_int(),height.get_value_as_int(),tile.get_value_as_int(),ceiling.get_value_as_int(),self.region_id,site.get_active())):
                self.sync_regions(target);self.map.fit()
        elif result==2:self.change(lambda p:connect(p,self.k,self.region_id,dest.get_active(),wall.get_active(),h.get_value_as_int()))
        d.destroy()
    def settings(self):
        if self.p["version"]>=2:
            from custom_ui import settings
            try:settings(self)
            except (ValueError,OSError) as exc:self.error(exc)
            return
        d=dialog("Mission settings",self);b=pad(dialog_body(d),14);b.set_spacing(8)
        pack(b,label("Mission title"));title=pack(b,Gtk.Entry());title.set_text(self.p["title"])
        caption = "Briefing (leave empty to use retail text with original events)" if map_library.slot(self.path) else "Briefing"
        pack(b,label(caption));brief=Gtk.TextView();brief.set_wrap_mode(Gtk.WrapMode.WORD_CHAR)
        brief.get_buffer().set_text(self.p["briefing"]);pack(b,scrolled(brief,-1,85),True)
        logic=pack(b,combo(["Custom mission events","Original mission events"],int(self.p["logic"]=="original")))
        sky=None
        if self.region() and self.k.game=="gp2":
            pack(b,label(f"Sky colour · dome {self.region_id+1}"))
            sky=pack(b,Gtk.ColorButton());col=Gdk.RGBA()
            col.parse("#"+"".join(f"{c:02x}" for c in self.p["skies"].get(str(self.region_id),self.region().sky)));sky.set_rgba(col)
        d.add_button("Apply",Gtk.ResponseType.OK);d.show_all()
        if d.run()==Gtk.ResponseType.OK:
            def apply(p):
                buf=brief.get_buffer();p.update(title=title.get_text(),briefing=buf.get_text(*buf.get_bounds(),True),logic="original" if logic.get_active() else "custom")
                if p["logic"]=="custom" and self.p["logic"]=="original" and "survey" not in entities(p):
                    p["script"]='objective 1 "Finish the patrol."\nStartup\n  ObjectiveAvailable 1\n'
                if sky:
                    col=sky.get_rgba();p["skies"][str(self.region_id)]=[round(255*v) for v in (col.red,col.green,col.blue)]
            self.change(apply)
        d.destroy()
    def check(self):
        try:
            from build import linked_assets
            validate(self.p);require_games(editor=True,project=self.p);bank=linked_assets(self.p)
            self.notice(f"Check passed  ·  {len(self.p['props'])} placed props  ·  {len(self.p['cells'])} painted cells  ·  {len(bank.changed)} linked resources")
        except Exception as e:self.error(e)
    def discard(self):
        if self.p==self.saved:return True
        d=Gtk.MessageDialog(transient_for=self,modal=True,message_type=Gtk.MessageType.QUESTION,text="Save your changes?")
        d.add_button("Cancel",Gtk.ResponseType.CANCEL);d.add_button("Discard",Gtk.ResponseType.NO);d.add_button("Save",Gtk.ResponseType.YES)
        result=d.run();d.destroy()
        return result==Gtk.ResponseType.NO or (result==Gtk.ResponseType.YES and self.save())
    def new(self):
        if self.child:
            self.notice("Stop the current playtest before changing maps.")
            return
        from custom_ui import create_dialog
        try:
            p=create_dialog(self)
            if p and self.discard():self.install(p,None)
        except (ValueError,OSError) as exc:self.error(exc)
    def install(self,p,path):
        self.debug=None
        self.recovery.clear()
        self.opened=players.origin(path)
        self.p=p;self.path=path;self.campaign_slot=map_library.slot(path);self.saved=deepcopy(p);self.history=[];self.future=[];self.reset_view()
    def choose_file(self,writing):
        action=Gtk.FileChooserAction.SAVE if writing else Gtk.FileChooserAction.OPEN
        d=Gtk.FileChooserDialog(title="Save map" if writing else "Open map",transient_for=self,action=action)
        d.add_button("Cancel",Gtk.ResponseType.CANCEL);d.add_button("Save" if writing else "Open",Gtk.ResponseType.OK)
        filt=Gtk.FileFilter();filt.set_name("GPed map projects");filt.add_pattern("*.gped");d.add_filter(filt)
        folder = map_library.library_root()
        try:
            if writing:
                if self.path and not map_library.slot(self.path) and self.path.parent != ROOT / "examples/gped":
                    folder = self.path.parent
                else:
                    folder = custom_folder() if self.p["version"] >= 2 else folder / "Custom"
                    folder.mkdir(parents=True, exist_ok=True)
            else:
                issues = map_library.prepare()
                if self.p["version"] >= 2:
                    folder = custom_folder()
                    folder.mkdir(parents=True, exist_ok=True)
                    if map_library.library_root().is_dir():
                        d.add_shortcut_folder(str(map_library.library_root()))
                elif custom_folder().is_dir():
                    d.add_shortcut_folder(str(custom_folder()))
                if issues:
                    self.notice("Map library: " + " · ".join(issues))
        except OSError as exc:
            self.notice(f"Cannot prepare the map folder: {exc}")
            folder = self.path.parent if self.path else Path.home()
        d.set_current_folder(str(folder))
        if writing:
            d.set_do_overwrite_confirmation(True)
            d.set_current_name(self.path.name if self.path else "Untitled.gped")
        while d.run()==Gtk.ResponseType.OK:
            name=d.get_filename()
            if not name:break
            path=Path(name)
            if writing and path.suffix.lower()!=".gped":
                d.set_current_name(path.name+".gped")
                if Path(name+".gped").exists():continue
                path=Path(name+".gped")
            d.destroy()
            return path
        d.destroy()
    def open(self):
        if self.child:
            self.notice("Stop the current playtest before changing maps.")
            return
        path=self.choose_file(False)
        if not path:return
        try:
            installed = map_library.slot(path)
            # Keep the normal campaign shortcut, without promoting aliases or stale revisions.
            if installed and players.origin(path):
                path = installed[2]
            if self.discard():self.install(load(path),path)
        except Exception as e:self.error(e)
    def save(self,as_new=False):
        path = self.path
        try:
            choose = as_new or path is None or path.parent == ROOT / "examples/gped"
            if choose:
                path = self.choose_file(True)
            if not path:return False
            installed = map_library.slot(path)
            if installed and choose:
                raise ValueError("Use Save on the open campaign mission to replace it, or choose a custom filename outside the campaign folders.")
            if installed:
                path = installed[2]
                map_library.publish(path, self.p, self.saved)
            else:
                save(path,self.p)
        except Exception as e:self.error(e);return False
        self.opened=players.origin(path)
        self.saved=deepcopy(self.p);self.recovery.clear();self.path=path;self.campaign_slot=installed;self.refresh();self.notice(f"Saved {path}");return True
    def restore_retail(self):
        if self.child:
            self.notice("Stop the current playtest before changing maps.")
            return
        installed = map_library.slot(self.path)
        if not installed:return
        d = Gtk.MessageDialog(transient_for=self, modal=True, message_type=Gtk.MessageType.QUESTION,
                              text=f"Restore {installed[1][3]} from retail media?")
        d.format_secondary_text("This replaces the installed mission and discards unsaved edits to this map.")
        d.add_button("Cancel",Gtk.ResponseType.CANCEL)
        d.add_button("Restore retail mission",Gtk.ResponseType.OK)
        confirmed = d.run() == Gtk.ResponseType.OK
        d.destroy()
        if confirmed:
            try:
                p = map_library.publish(installed[2], self.p, self.saved, restore=True)
                self.install(p, installed[2])
                self.notice(f"Restored {installed[1][3]}")
            except Exception as exc:self.error(exc)
    def restart(self):
        self.restart_requested=True;self.stop()
    def play(self):
        if self.child:
            self.stop();return
        pin=self.diagnostic.take()
        try:
            validate(self.p)
            require_games(editor=True,project=self.p)
            record=players.session(self.p,self.opened,False,pin)
            from custom_maps import hud_layout
            profile = dict(self.graphics)
            profile["Editor.Layout"] = hud_layout()
            self.close_browsers()
            self.perspective.live.pause()
            self.playview.start(profile["Editor.Window"]=="embedded")
            base=ROOT/".local/gped/sessions";base.mkdir(parents=True,exist_ok=True)
            self.session=tempfile.TemporaryDirectory(prefix="play-",dir=base)
            self.run_dir=Path(self.session.name)
            save(self.run_dir/"snapshot.gped",self.p,private=True)
            (self.run_dir/"graphics.json").write_text(json.dumps(profile))
            from play_debug import PlayDebug
            (self.run_dir/"player.json").write_text(json.dumps(record))
            self.debug=PlayDebug(self.p)
            self.log=(self.run_dir/"play.log").open("w")
            self.log_seen=0;self.log_partial=b"";self.play_status=None
            worker_env=os.environ.copy()
            worker_env["GPED_PLAYTEST_STATE"]=str(self.run_dir/"mission-state.json")
            if self.playview.bridge:worker_env.update(self.playview.bridge.env)
            elif self.playview.display is not None:worker_env["SDL_VIDEODRIVER"]="x11"
            self.child=subprocess.Popen([sys.executable,str(ROOT/"GPed"),"--session",str(self.run_dir/"snapshot.gped")],
                                        stdout=self.log,stderr=subprocess.STDOUT,start_new_session=True,env=worker_env)
            self.play_btn.set_label("■  Stop test");self.notice(" ".join(filter(None,("Building a private playtest…",self.playview.fallback))))
            GLib.timeout_add(350,self.poll)
        except Exception as e:
            self.abandon_play();self.error(e)
    def abandon_play(self):
        """Release a playtest that failed before its worker started."""
        if self.child:return
        self.playview.release();self.root_stack.set_visible_child_name("editor")
        if getattr(self,"log",None):self.log.close();self.log=None
        if self.debug:self.debug.close()
        if getattr(self,"session",None):self.session.cleanup();self.session=None
    def poll(self):
        if not self.child:return False
        result=self.child.poll()
        self.debug.sample(self.child.pid,self.run_dir)
        logfile=self.run_dir/"play.log"
        with logfile.open("rb") as f:
            size=os.fstat(f.fileno()).st_size
            # Scan everything written since the last poll. The players can log
            # several kilobytes at startup, which pushed the worker's status
            # line (including the first game's Level Select instruction) out
            # of a fixed-size tail before the first poll.
            f.seek(self.log_seen);fresh=self.log_partial+f.read(size-self.log_seen);self.log_seen=size
            f.seek(max(0,size-6000));log=f.read().decode(errors="replace")
        lines=fresh.split(b"\n");self.log_partial=lines.pop()[-4096:]
        status=next((line for line in reversed(lines) if line.startswith(b"GPed ")),None)
        if status is not None:self.play_status=status.decode(errors="replace").rstrip("\r")
        if result is None:
            if self.debug.observed or not sys.platform.startswith("linux"):self.playview.find(self.child.pid)
            # Keep the reason for a separate game window beside worker progress.
            if status is not None:self.notice(" ".join(filter(None,(self.play_status,self.playview.fallback))))
            return True
        complete = self.debug.data.get("result")==1 and self.p["version"]>=2
        self.debug.close()
        self.child=None;self.playview.release();self.root_stack.set_visible_child_name("editor");self.log.close();self.play_btn.set_label("▶  Play map")
        self.workspace.views[self.workspace.active].grab_focus()
        self.perspective.queue_render()
        if result not in (0,-signal.SIGTERM,-signal.SIGKILL):
            keep=ROOT/".local/gped"/("error-"+self.run_dir.name+".log")
            import shutil
            shutil.copyfile(logfile,keep);self.error(f"{log.strip().splitlines()[-1:] or result}\nFull log: {keep}")
        elif complete and not self.restart_requested:
            self.notice("Mission complete · "+self.p["debrief"])
        else:self.notice("Playtest ended. Map edits are ready to continue.")
        self.session.cleanup()
        if self.restart_requested:
            self.restart_requested=False
            # Render callbacks can continually outrank an idle source.
            # Relaunch on the next main-loop turn at normal priority.
            GLib.timeout_add(1,self.play)
        return False
    def stop(self):
        if self.child and self.child.poll() is None:
            # The worker may exit between poll and kill.
            try:os.killpg(self.child.pid,signal.SIGTERM)
            except ProcessLookupError:pass
            try:self.child.wait(2)
            except subprocess.TimeoutExpired:
                try:os.killpg(self.child.pid,signal.SIGKILL)
                except ProcessLookupError:pass
                self.child.wait()
    def closing(self,*_):
        if not self.discard():return True
        if self.child:self.stop();self.poll()
        self.recovery.clear()
        try:self.workspace.save()
        except OSError as exc:print(f"GPed workspace preferences: {exc}",file=sys.stderr)
        return False
    def key(self,_w,event):
        name=Gdk.keyval_name(event.keyval) or "";ctrl=bool(event.state&Gdk.ModifierType.CONTROL_MASK)
        if self.child and self.root_stack.get_visible_child_name()=="test":
            if name=="F5" and event.state & Gtk.accelerator_get_default_mod_mask()==Gdk.ModifierType.SHIFT_MASK:
                self.stop();return True
            return False
        shift=bool(event.state&Gdk.ModifierType.SHIFT_MASK)
        if ctrl and name.lower() in ("s","o","n"):
            {"s":lambda:self.save(shift),"o":self.open,"n":self.new}[name.lower()]();return True
        if isinstance(_w.get_focus(),(Gtk.Entry,Gtk.TextView)):return False
        if ctrl and name.lower() in ("z","y"):self.undo(shift or name.lower()=="y");return True
        if ctrl and name.lower()=="d":self.duplicate();return True
        if name=="Tab" and self.get_focus() in self.workspace.views.values():self.switch_view();return True
        if name=="F5" and not shift:self.play();return True
        if name=="Delete":self.delete();return True
        if name=="F6":self.workspace.toggle_panels();return True
        if name=="Home":self.workspace.fit();return True
        if name=="Escape":
            for view in self.elevations.values():view.cancel()
            self.set_tool("Select");return True
        return False
