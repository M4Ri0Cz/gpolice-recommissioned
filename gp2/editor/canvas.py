"""Orthographic district view, anchored zoom, snapping, picking and mesh inspection."""
import math
from snap_grid import spacing
import struct
from functools import lru_cache
import cairo
from media import CELL,u16
from terrain import view_cell,display_cell,block_preview,location
from assets import bounds
from world_assets import COMPACT_GROUND,COMPACT_LOD
import view_units as ui
from view_colours import ORIGINAL_PLAN

PALETTE={"player":"#f3c56c","actor":"#ed9476","point":"#7bcada","prop":"#c5c59a","gate":"#af99de","lamp":"#d9f6a2","compound":"#aca9e8"}


@lru_cache(maxsize=256)
def rgb(hexcode):
    c=hexcode.lstrip("#")
    return tuple(int(c[i:i+2],16)/255 for i in (0,2,4))

def colour(cr,hexcode,alpha=1):
    cr.set_source_rgba(*rgb(hexcode),alpha)

def text_at(cr,x,y,label,size=11,color="#a3b6b8",bold=False):
    colour(cr,color);cr.select_font_face("sans",cairo.FONT_SLANT_NORMAL,cairo.FONT_WEIGHT_BOLD if bold else cairo.FONT_WEIGHT_NORMAL)
    cr.set_font_size(size);cr.move_to(x,y);cr.show_text(label)

@lru_cache(maxsize=1024)
def footprint(k,rid):
    s=k.get(rid)
    if k.game=="gp2":
        if u16(s,0) in (COMPACT_GROUND,COMPACT_LOD):return None
        b=struct.unpack_from("<6h",s,28);scale=u16(s,2)/256
    else:
        if len(s)<86:return None
        b=struct.unpack_from("<6h",s,66);scale=u16(s,8)/256
    return [i*scale for i in b]

@lru_cache(maxsize=320)
def tile_image(k,tile,detail=(),palette=ORIGINAL_PLAN):
    # The palette is part of the bounded cache key. Keep the catalogue and
    # GTK renderer independent of the active Qt workspace.
    ground = rgb(palette.ground)
    fill = rgb(palette.building)
    edge = rgb(palette.outline)
    side=256;surf=cairo.ImageSurface(cairo.FORMAT_RGB24,side,side);cr=cairo.Context(surf)
    colour(cr,palette.ground);cr.paint()
    roads,stamps=block_preview(k,tile,detail)
    for (x,z),(base,turn,height,upper,ut,uy) in roads.items():
        tone=(abs(base*7)%9)/150
        if palette is ORIGINAL_PLAN:
            tone += .14
            cr.set_source_rgb(tone*.78,tone,tone*1.06)
        else:
            if palette.light:
                tone = 0 if base in (0, 1) else -.5*tone
            cr.set_source_rgb(ground[0]+tone, ground[1]+tone, ground[2]+tone)
        cr.rectangle(x*32,(7-z)*32,32.2,32.2);cr.fill()
        if upper:
            cr.save();cr.translate(x*32+16,(7-z)*32+16);cr.rotate(ut*math.pi/2)
            colour(cr,palette.bridge);cr.rectangle(-12,-16,24,32);cr.fill();cr.restore()
        if 2<=base<=40:
            cr.save();cr.translate(x*32+16,(7-z)*32+16);cr.rotate(turn*math.pi/2)
            colour(cr,palette.road);cr.rectangle(-7,-16,14,32);cr.fill()
            colour(cr,palette.lane);cr.set_line_width(.65);cr.set_dash([3,4]);cr.move_to(0,-16);cr.line_to(0,16);cr.stroke();cr.restore()
    for rid,(x,y,z,angle) in stamps:
        b=footprint(k,rid)
        if not b or b[4]-b[1]<450 or b[3]-b[0]<128:continue
        cr.save();cr.translate(x*side/CELL,side-z*side/CELL);cr.rotate(angle*math.tau/65536)
        f=side/CELL;h=max(0,min(.19,(b[4]-b[1])/175000))
        cr.rectangle(b[0]*f,-b[5]*f,max(.9,(b[3]-b[0])*f),max(.9,(b[5]-b[2])*f))
        if palette is ORIGINAL_PLAN:
            cr.set_source_rgb(.19+h,.25+h,.26+h);cr.fill_preserve()
            cr.set_source_rgb(.32+h,.39+h,.38+h)
        else:
            if palette.light:
                h = -h
            cr.set_source_rgb(fill[0]+h,fill[1]+h,fill[2]+h);cr.fill_preserve()
            cr.set_source_rgb(edge[0]+h,edge[1]+h,edge[2]+h)
        cr.set_line_width(.7);cr.stroke();cr.restore()
    return surf


class PlanView:
    colours = ORIGINAL_PLAN

    def init_plan(self, host):
        self.failed_shapes = set()
        self.host=host;self.zoom=.00055;self.cx=0;self.cz=0;self.drag=None;self.hover=None;self.pending_fit=True

    def screen(self,x,z):
        return (self.get_allocated_width()/2+(x-self.cx)*self.zoom,self.get_allocated_height()/2-(z-self.cz)*self.zoom)
    def world(self,x,y):
        return (round(self.cx+(x-self.get_allocated_width()/2)/self.zoom),
                round(self.cz-(y-self.get_allocated_height()/2)/self.zoom))
    def fit(self):
        if not self.get_mapped() or self.get_allocated_width()<2:
            self.pending_fit=True;return False
        self.pending_fit=False
        k=self.host.k;r=self.host.region()
        if r:
            self.cx=r.x+r.columns*CELL/2;self.cz=r.z+r.rows*CELL/2
            self.zoom=max(.00004,min((self.get_allocated_width()-36)/(r.columns*CELL),(self.get_allocated_height()-54)/(r.rows*CELL)))
        else:
            objects=list(self.host.scene.values());b=bounds([(o["x"],0,o["z"]) for o in objects])
            self.cx=(b[0]+b[3])/2;self.cz=(b[2]+b[5])/2
            self.zoom=min(max(300,self.get_allocated_width()-36)/max(65536,b[3]-b[0]),max(240,self.get_allocated_height()-50)/max(65536,b[5]-b[2]))
        self.queue_draw();return False
    def draw(self,_w,cr):
        if self.pending_fit:self.fit()
        h=self.host;k=h.k;w=self.get_allocated_width();height=self.get_allocated_height()
        palette = self.colours
        colour(cr,palette.background);cr.paint()
        if k is None:return False
        r=h.region();reg=h.region_id
        if r and h.visible["Terrain"]:
            side=CELL*self.zoom
            for j in range(r.columns*r.rows):
                x,y=self.screen(r.x+(j%r.columns)*CELL,r.z+(r.rows-j//r.columns)*CELL)
                if x>w or x+side<0 or y>height or y+side<0:continue
                tile,turn,level,detail=view_cell(h,j)
                source,tile,variant=display_cell(k,tile,detail)
                cr.save();cr.translate(x+side/2,y+side/2);cr.rotate(turn*math.pi/2)
                cr.scale(side/256,side/256);cr.set_source_surface(tile_image(source,tile,variant,palette),-128,-128)
                cr.rectangle(-128,-128,256,256);cr.fill();cr.restore()
                if level:
                    colour(cr,"#fdbe70" if level>0 else "#496cb6",min(.45,.08*abs(level)))
                    cr.rectangle(x,y,side,side);cr.fill()
                if side>ui.size(86):
                    name = h.p.get("blocks",{}).get(f"{reg}/{j}",{}).get("recipe",{}).get("source",str(tile))
                    ink = palette.ink if palette.light else palette.lettering
                    text_at(cr,x+ui.size(4),y+ui.size(13),name,ui.size(9),
                            "#8a9b9c" if palette is ORIGINAL_PLAN else ink)
        if h.grid_on:
            step = spacing(h.snap, self.zoom)
            left,top=self.world(0,0);right,bottom=self.world(w,height)
            # Draw the same snapped coordinates at two strengths. Keep
            # roads and heights visible through the light wire grid.
            weights = (.41, .80) if palette.light else (.15, .25)
            if palette is ORIGINAL_PLAN:
                weights = (.24,)
            cr.set_line_width(.7 if palette is ORIGINAL_PLAN else 1)
            for major, opacity in enumerate(weights):
                colour(cr, palette.grid, opacity)
                for i in range(left//step, right//step+1):
                    if len(weights) == 1 or (i%4 == 0) == major:
                        xx=self.screen(i*step,0)[0];cr.move_to(xx,0);cr.line_to(xx,height)
                for i in range(bottom//step, top//step+1):
                    if len(weights) == 1 or (i%4 == 0) == major:
                        yy=self.screen(0,i*step)[1];cr.move_to(0,yy);cr.line_to(w,yy)
                cr.stroke()
        if r:
            x,y=self.screen(r.x,r.z+r.rows*CELL);cr.rectangle(x,y,r.columns*CELL*self.zoom,r.rows*CELL*self.zoom)
            colour(cr,palette.bounds);cr.set_line_width(1.3);cr.stroke()
        if not r and h.visible["Terrain"]:
            from orbital import layout
            from space_assets import orbital_radius
            for i, sector in enumerate(layout(k, h.p)):
                radius = sector["radius"]
                if "sectors" in h.p:radius=orbital_radius(radius)
                x, y = self.screen(sector["x"]-radius,sector["z"]+radius)
                side = 2*radius*self.zoom
                colour(cr,palette.bounds);cr.set_line_width(1.3)
                if "sectors" in h.p:cr.arc(x+side/2,y+side/2,side/2,0,math.tau)
                else:cr.rectangle(x,y,side,side)
                cr.stroke()
                if h.labels_on:text_at(cr,x+4,y+13,f"Sector {i+1}",10,palette.ink if palette.light else palette.lettering)
        if r and getattr(h,"construction",None):h.construction.overlay(self,cr)
        # Import here because elevation also uses the Plan palette and text helpers.
        from elevation import draw_wire
        left, top = self.world(0, 0)
        right, bottom = self.world(w, height)
        for key, obj in sorted(h.scene.items(), key=lambda row: row[0] in h.selection):
            if h.shown(obj):
                selected = key in h.selection
                ink = (palette.selection or PALETTE[obj.get("kind", "prop")]) if selected else (
                    palette.ink if palette.light else palette.lettering)
                draw_wire(self, cr, obj, *self.marker_world(obj, selected), selected,
                          (left, right, bottom, top), 0, 2, None, 0, ink)
        if h.visible["Links"]:
            for a,b in h.links:
                if a not in h.scene or b not in h.scene:continue
                a,b=h.scene[a],h.scene[b]
                if not h.shown(a) or not h.shown(b):continue
                x,y=self.screen(a["x"],a["z"]);xx,yy=self.screen(b["x"],b["z"])
                colour(cr,palette.link,.67);cr.set_line_width(1.5);cr.set_dash([5,4]);cr.move_to(x,y);cr.line_to(xx,yy);cr.stroke();cr.set_dash([])
                aa=math.atan2(yy-y,xx-x);cr.move_to(xx,yy)
                cr.line_to(xx-9*math.cos(aa-.45),yy-9*math.sin(aa-.45));cr.line_to(xx-9*math.cos(aa+.45),yy-9*math.sin(aa+.45));cr.fill()
        labels = []
        for key, o in h.scene.items():
            if h.shown(o) and key != h.selected:
                self.marker(cr, key, o, labels)
        if h.selected in h.scene and h.shown(h.scene[h.selected]):
            self.marker(cr, h.selected, h.scene[h.selected], labels)
        self.draw_labels(cr, labels)
        if self.drag and self.drag[0]=="box" and self.hover:
            _,left,top,_=self.drag;right,bottom=self.screen(*self.hover)
            box = "#82c9d3" if palette is ORIGINAL_PLAN else palette.selection or palette.link
            colour(cr,box,.18);cr.rectangle(left,top,right-left,bottom-top);cr.fill_preserve()
            colour(cr,box);cr.set_line_width(1.5);cr.stroke()
        if h.tool=="Paint" and self.hover and r:
            hit=location(h.regions,*self.hover)
            if hit and hit[0]==reg:
                j=hit[1];x,y=self.screen(r.x+(j%r.columns)*CELL,r.z+(r.rows-j//r.columns)*CELL)
                size=CELL//(1,4,8)[getattr(h,"paint_scale",0)]
                x,y=self.screen((self.hover[0]//size)*size,(self.hover[1]//size+1)*size)
                preview = "#68b9ff" if palette is ORIGINAL_PLAN else palette.link
                colour(cr,preview,.25);cr.rectangle(x,y,size*self.zoom,size*self.zoom);cr.fill_preserve()
                colour(cr,preview);cr.stroke()
        scale=512
        while scale*self.zoom<ui.size(55):scale*=2
        sw = scale*self.zoom
        legend = f"{scale:,} units" + (f"    Grid {step:,}" if h.grid_on else "")
        cr.select_font_face("sans", cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_NORMAL)
        cr.set_font_size(ui.size(10))
        box_width = max(sw, cr.text_extents(legend).x_advance) + ui.size(18)
        colour(cr,palette.legend,.9)
        cr.rectangle(ui.size(8),height-ui.size(36),box_width,ui.size(29));cr.fill()
        text_at(cr,ui.size(16),height-ui.size(20),legend,ui.size(10),palette.lettering)
        colour(cr,"#acbdba" if palette is ORIGINAL_PLAN else palette.lettering);cr.set_line_width(ui.factor);cr.move_to(ui.size(16),height-ui.size(15));cr.rel_line_to(sw,0);cr.stroke()
        return False
    def marker_world(self, o, selected):
        if self.drag and self.drag[0]=="object" and selected and self.hover:
            primary=self.host.scene[self.host.selected];px,pz=self.host.snapped(*self.hover)
            axis=self.host.axis_mode
            return (o["x"]+(0 if axis==2 else px-primary["x"]),o["z"]+(0 if axis==1 else pz-primary["z"]))
        return o["x"], o["z"]

    def marker(self,cr,key,o,labels):
        kind=o.get("kind","prop");selected=key in self.host.selection
        x,y=self.screen(*self.marker_world(o, selected))
        w=self.get_allocated_width();h=self.get_allocated_height()
        if not -8<x<w+8 or not -8<y<h+8:return
        col=PALETTE[kind];size=7 if kind=="player" else 5
        cr.save();cr.translate(x,y);cr.scale(ui.factor,ui.factor)
        cr.save();cr.rotate(o["yaw"]*math.tau/65536)
        if kind in ("player","actor"):
            cr.move_to(0,-size*1.5);cr.line_to(size,size);cr.line_to(0,size*.45);cr.line_to(-size,size);cr.close_path()
        elif kind in ("point","gate"):
            cr.move_to(0,-size-1);cr.line_to(size+1,0);cr.line_to(0,size+1);cr.line_to(-size-1,0);cr.close_path()
        else:cr.rectangle(-5,-5,10,10)
        colour(cr,col);cr.fill_preserve();colour(cr,self.colours.ink);cr.set_line_width(1.25);cr.stroke();cr.restore()
        if selected:
            colour(cr,self.colours.selection or col);cr.set_line_width(1.5);cr.arc(0,0,12,0,math.tau);cr.stroke()
        if selected or (self.host.labels_on and (kind=="player" or key in self.host.p["objects"] or key in self.host.p["props"])):
            labels.append((x, y, o["name"][:35], col, selected))
        cr.restore()

    def draw_labels(self, cr, labels):
        # Give the primary selection first choice of space in a crowded district.
        cr.save()
        cr.scale(ui.factor, ui.factor)
        w = self.get_allocated_width() / ui.factor
        h = self.get_allocated_height() / ui.factor
        occupied = []
        for x, y, name, col, selected in sorted(reversed(labels), key=lambda row: not row[-1]):
            x, y = x / ui.factor, y / ui.factor
            cr.select_font_face("sans", cairo.FONT_SLANT_NORMAL,
                                cairo.FONT_WEIGHT_BOLD if selected else cairo.FONT_WEIGHT_NORMAL)
            cr.set_font_size(11)
            width = cr.text_extents(name).x_advance + 12
            for dx, dy in ((14,-10), (-14-width,-10), (14,-31), (-14-width,-31), (14,11), (-14-width,11)):
                left = max(1, min(x + dx, w - width - 1))
                top = max(1, min(y + dy, h - 20))
                if any(abs(top-oy) < 20 and left < ox+ow+2 and left+width+2 > ox for ox, oy, ow in occupied):
                    continue
                occupied.append((left, top, width))
                colour(cr, self.colours.background if self.colours is ORIGINAL_PLAN else self.colours.legend, .92)
                cr.rectangle(left, top, width, 19)
                cr.fill()
                text_at(cr, left + 6, top + 13, name, 11, col, selected)
                break
        cr.restore()

    def zoom_by(self,e,d):
        x,z=self.world(e.x,e.y)
        if not d:return True
        self.zoom=max(.00002,min(.07,self.zoom*1.23**(-d)))
        xx,zz=self.world(e.x,e.y);self.cx+=x-xx;self.cz+=z-zz;self.queue_draw();return True
    def press(self,_w,e):
        self.grab_focus();h=self.host;x,z=self.world(e.x,e.y)
        if e.button in (2,3):
            self.drag=("pan",e.x,e.y,self.cx,self.cz);return True
        if e.button!=1:return False
        if h.tool=="Select":
            candidates=[]
            for key,o in h.scene.items():
                if h.shown(o) and not h.locked[h.layer(o)]:
                    xx,yy=self.screen(o["x"],o["z"]);dist=math.hypot(xx-e.x,yy-e.y)
                    if dist<=ui.size(12):candidates.append((dist,key))
            if candidates:
                key=min(candidates)[1]
                if e.state&ui.SHIFT:h.pick_object(key,True)
                elif key not in h.selection:h.select(key)
                else:h.select_many([k for k in h.selection if k!=key]+[key])
                if key==h.selected:self.drag=("object",e.x,e.y)
            else:
                self.drag=("box",e.x,e.y,bool(e.state&ui.SHIFT))
                self.hover=(x,z)
        else:h.place(x,z)
        return True
    def motion(self,_w,e):
        self.hover=self.world(e.x,e.y)
        if self.drag and self.drag[0]=="pan":
            _,x,y,cx,cz=self.drag;self.cx=cx+(x-e.x)/self.zoom;self.cz=cz+(e.y-y)/self.zoom
        self.host.coords.set_text(f"X  {self.hover[0]:,}     Z  {self.hover[1]:,}")
        if self.drag or self.host.tool == "Paint":
            self.queue_draw()
        return True
    def release(self,_w,e):
        if self.drag and self.drag[0]=="object" and math.hypot(e.x-self.drag[1],e.y-self.drag[2])>3:
            self.host.move_selected(*self.host.snapped(*self.world(e.x,e.y)))
        if self.drag and self.drag[0]=="box":
            _,x,y,extend=self.drag;h=self.host
            keys=list(h.selection) if extend else []
            for key,o in h.scene.items():
                xx,yy=self.screen(o["x"],o["z"])
                if (min(x,e.x)<=xx<=max(x,e.x) and min(y,e.y)<=yy<=max(y,e.y)
                    and h.shown(o) and not h.locked[h.layer(o)]):keys.append(key)
            h.select_many(keys)
        self.drag=None;self.queue_draw();return True
