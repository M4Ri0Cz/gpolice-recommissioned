"""Orthographic authoring views. All coordinates and editing deltas are native units."""
from collections import OrderedDict
from concurrent.futures import ThreadPoolExecutor
from functools import lru_cache
import os
import math
from snap_grid import spacing
import struct

import cairo
import numpy as np
from actors import donor_actor
from canvas import PALETTE, colour, text_at
import view_units as ui
from view_colours import ORIGINAL_ELEVATION
from media import CELL, resolve, u32
from orbital import layout
from perspective import UNIT, batches, block_centre, block_contents
from preview_lighting import detail_chain, lit_batches
from space_assets import orbital_radius, rotation
from terrain import view_cell, display_cell, cell_value
from world_assets import rotate


@lru_cache(maxsize=192)
def mesh_edges(kit, resource, compound=False):
    """Deduplicate triangle edges once, including the transforms of orbital pieces."""
    pieces = []
    if compound:
        raw = kit.get(resource)
        for index in range(u32(raw, 4)):
            primary, alternate, x, y, z, flags = struct.unpack_from("<II3iI", raw, 8 + 24 * index)
            rid = alternate if flags & 1 else primary
            if rid:
                try:
                    first = detail_chain(kit, rid)[0][0]
                    data = lit_batches(kit, first)
                except (ValueError, KeyError, IndexError, struct.error):
                    continue
                pieces.extend(buf[:, :3] * UNIT + (x, y, z) for buf in data.values())
    else:
        pieces.extend(buf[:, :3] * UNIT for buf in batches(kit, resource).values())
    if not pieces:
        return np.empty((0, 2, 3))
    triangles = np.concatenate(pieces).reshape(-1, 3, 3)
    points, indices = np.unique(triangles.reshape(-1, 3), axis=0, return_inverse=True)
    faces = indices.reshape(-1, 3)
    pairs = np.concatenate([faces[:, [0, 1]], faces[:, [1, 2]], faces[:, [2, 0]]])
    return points[np.unique(np.sort(pairs, axis=1), axis=0)]


@lru_cache(maxsize=256)
def oriented_edges(kit, resource, compound, yaw, pitch, roll):
    if not compound and not pitch and not roll:
        edges = mesh_edges(kit, resource).copy()
        edges[..., 0], edges[..., 2] = rotate(edges[..., 0].copy(), edges[..., 2].copy(), yaw)
        return edges
    axes = np.array(rotation(yaw, pitch, roll)).reshape(3, 3) / 16384.
    return mesh_edges(kit, resource, compound) @ axes


@lru_cache(maxsize=4)
def district_stamps(kit, region, cells):
    """Place each stock model in world space, including edits to individual cells."""
    result = []
    for index, (tile, turn, level, detail) in enumerate(cells):
        cx, cz = block_centre(region, index)
        try:
            source, tile, local = display_cell(kit,tile,detail)
            stamps, _, _ = block_contents(source, tile, local)
        except (ValueError, KeyError, IndexError, struct.error):
            continue
        for rid, (x, y, z, yaw) in stamps:
            dx, dz = rotate(x - CELL // 2, z - CELL // 2, turn * 16384)
            result.append(((source,rid) if source is not kit else rid, cx + dx, y + level * 2048, cz + dz,
                           (yaw + turn * 16384) % 65536))
    return result


@lru_cache(maxsize=512)
def mesh_bounds(shape):
    edges = oriented_edges(*shape)
    if not len(edges):
        return None
    vertices = edges.reshape(-1, 3)
    return vertices.min(axis=0), vertices.max(axis=0)


def clip_edges(edges, depth, near, far):
    """Keep the portion of each wireframe edge inside the two slice planes."""
    a, b = edges[:, 0, depth], edges[:, 1, depth]
    keep = (np.minimum(a, b) <= far) & (np.maximum(a, b) >= near)
    edges = edges[keep]
    a, b = a[keep], b[keep]
    # Parallel edges that survived the overlap test are entirely inside.
    direction = b - a
    t0 = np.divide(near - a, direction, out=np.zeros_like(a), where=direction != 0)
    t1 = np.divide(far - a, direction, out=np.ones_like(a), where=direction != 0)
    t = np.clip(np.column_stack((np.minimum(t0, t1), np.maximum(t0, t1))), 0, 1)
    return edges[:, :1] + (edges[:, 1:] - edges[:, :1]) * t[..., None]


@lru_cache(maxsize=512)
def projected_path(shape, axis, band, vertical=1):
    edges = oriented_edges(*shape)
    if band:
        edges = clip_edges(edges, 2 - axis, *band)
    path = cairo.Context(cairo.RecordingSurface(cairo.CONTENT_ALPHA, None))
    # Coincident edges inside one stroke have the same coverage in Cairo.
    segments = edges[:, :, [axis, vertical]].reshape(-1, 4)
    start, end = segments[:, :2], segments[:, 2:]
    forward = (start[:, 0] < end[:, 0]) | ((start[:, 0] == end[:, 0]) & (start[:, 1] < end[:, 1]))
    ordered = np.where(forward[:, None], segments, segments[:, [2, 3, 0, 1]])
    _, indices = np.unique(ordered, axis=0, return_index=True)
    for u, y, v, height in segments[np.sort(indices)].tolist():
        if u != v or y != height:
            path.move_to(u, y)
            path.line_to(v, height)
    return path.copy_path()


# Cairo releases the GIL while stroking. Each job owns its surface and context.
CITY_WORKERS = min(4, len(os.sched_getaffinity(0)) if hasattr(os, "sched_getaffinity") else os.cpu_count() or 1)
city_workers = ThreadPoolExecutor(max_workers=CITY_WORKERS, thread_name_prefix="gped-city")


class CityProjection:
    """Visible model bounds and draw order for one district, axis and depth band."""

    def __init__(self, kit, stamps, axis, band):
        origins, bounds, path_ids = [], [], []
        path_table = {}
        seen = set()
        models = {}
        for rid, x, y, z, yaw in stamps:
            model = rid, yaw
            if model not in models:
                src,num=rid if isinstance(rid,tuple) else (kit,rid)
                shape = (src, num, False, yaw, 0, 0)
                try:
                    models[model] = shape, mesh_bounds(shape)
                except (ValueError, KeyError, IndexError, OSError, struct.error):
                    models[model] = shape, None
            shape, extent = models[model]
            if extent is None:
                continue
            lo, hi = extent
            u, depth = (x, z) if axis == 0 else (z, x)
            local_band = None
            if band:
                near, far = band[0] - depth, band[1] - depth
                if hi[2-axis] < near or lo[2-axis] > far:
                    continue
                if near > lo[2-axis] or far < hi[2-axis]:
                    local_band = near, far
            key = model, u, y, local_band
            if key in seen:
                continue
            seen.add(key)
            path_key = shape, local_band
            path_ids.append(path_table.setdefault(path_key, len(path_table)))
            origins.append((u, y))
            bounds.append((u + lo[axis], u + hi[axis], y + lo[1], y + hi[1]))
        self.bounds = np.asarray(bounds).reshape(-1, 4).T
        self.origins = np.asarray(origins).reshape(-1, 2).T
        self.path_ids = np.asarray(path_ids, dtype=np.intp)
        self.path_keys = list(path_table)

    def render(self, axis, centre, zoom, width, height, scale, pad, limits):
        left, right, bottom, top = limits
        xmin, xmax, ymin, ymax = self.bounds
        visible = (xmax >= left) & (xmin <= right) & (ymax >= bottom) & (ymin <= top)
        full_width, full_height = width + 2 * pad, height + 2 * pad
        ids = self.path_ids[visible]
        # Keep temporary masks bounded on large HiDPI displays.
        nbytes = cairo.ImageSurface.format_stride_for_width(cairo.FORMAT_A8, full_width*scale) * full_height*scale
        count = max(1, min(CITY_WORKERS, len(ids) // 240, (24 * 1024**2) // nbytes))
        paths = {}
        for index in np.unique(ids).tolist():
            shape, band = self.path_keys[index]
            paths[index] = projected_path(shape, axis, band)
        u, y = self.origins[:, visible]
        xs = ((u - centre[0]) * zoom + width / 2).tolist()
        ys = ((centre[1] - y) * zoom + height / 2).tolist()
        strokes = list(zip(map(paths.__getitem__, ids.tolist()), xs, ys))
        cuts = [i * full_width // count for i in range(count + 1)]
        low = (xmin[visible] - centre[0]) * zoom + width / 2 + pad - 2
        high = (xmax[visible] - centre[0]) * zoom + width / 2 + pad + 2

        def render_strip(j):
            # Keep the original surface extents and CTM for every stroke. Clipping
            # sloped lines at an internal strip boundary changes Cairo antialiasing.
            surface = cairo.ImageSurface(cairo.FORMAT_A8, full_width*scale, full_height*scale)
            surface.set_device_scale(scale, scale)
            layer = cairo.Context(surface)
            layer.translate(pad, pad)
            layer.set_line_width(.75)
            if count == 1:
                local = strokes
            else:
                selected, = np.nonzero((high >= cuts[j]) & (low <= cuts[j+1]))
                local = map(strokes.__getitem__, selected.tolist())
            for path, x, y in local:
                layer.save()
                layer.translate(x, y)
                layer.scale(zoom, -zoom)
                layer.append_path(path)
                layer.restore()
                layer.stroke()
            return surface

        if count == 1:
            return render_strip(0)
        surfaces = city_workers.map(render_strip, range(count))
        image = next(surfaces)
        layer = cairo.Context(image)
        layer.set_operator(cairo.OPERATOR_SOURCE)
        for j, surface in enumerate(surfaces, 1):
            layer.set_source_surface(surface, 0, 0)
            layer.rectangle(cuts[j], 0, cuts[j+1]-cuts[j], full_height)
            layer.fill()
        return image


def shape_for(kit, obj):
    kind = obj.get("kind", "prop")
    if kind == "compound":
        return kit, obj["resource"]
    if "asset" in obj:
        return resolve(obj["asset"], "SHP")
    if kind in ("actor", "player"):
        lib, idx = donor_actor(obj["donor_actor"]) if obj.get("donor_actor") else (kit, obj["template"])
        rid = u32(lib.script, lib.records[idx] + 12)
        if rid in lib.binding and lib.kind(rid) == "SHP":
            return lib, rid
    return None


def stroke_mesh(self, cr, shape, u, y, depth, limits, band, axis, vertical):
    if shape[:2] in self.failed_shapes:
        return
    hidden = 3 - axis - vertical
    try:
        bounds = mesh_bounds(shape)
        if bounds is None:
            return
        lo, hi = bounds
        left, right, bottom, top = limits
        if (u + hi[axis] < left or u + lo[axis] > right or
                y + hi[vertical] < bottom or y + lo[vertical] > top):
            return
        local_band = None
        if band:
            near, far = band[0] - depth, band[1] - depth
            if hi[hidden] < near or lo[hidden] > far:
                return
            if near > lo[hidden] or far < hi[hidden]:
                local_band = (near, far)
        path = projected_path(shape, axis, local_band, vertical)
    except (ValueError, KeyError, IndexError, OSError, struct.error):
        self.failed_shapes.add(shape[:2])
        return
    cr.save()
    cr.translate(*self.screen(u, y))
    cr.scale(self.zoom, -self.zoom)
    cr.append_path(path)
    cr.restore()
    cr.stroke()

def draw_wire(self, cr, obj, u, v, selected, limits, axis, vertical, band, depth, ink):
    try:
        lib = self.host.k
        if obj.get("kind") == "player" and self.host.p["version"] >= 2:
            from custom_maps import VEHICLES
            from media import kit
            lib = kit("gp2", VEHICLES[self.host.p["vehicle"]])
            obj = dict(obj, template=lib.player)
        source = shape_for(lib, obj)
    except (ValueError, KeyError, IndexError, OSError, struct.error):
        return
    if source:
        shape = (*source, obj.get("kind") == "compound", obj["yaw"],
                 obj.get("pitch", 0), obj.get("roll", 0))
        colour(cr, ink)
        cr.set_line_width(1.1 if selected else .8)
        stroke_mesh(self, cr, shape, u, v, depth, limits, band, axis, vertical)


class ElevationView:
    colours = ORIGINAL_ELEVATION

    def init_elevation(self, host, horizontal):
        self.host = host
        self.axis = horizontal
        self.depth = "z" if horizontal == "x" else "x"
        self.centre = (0, 0)
        self.zoom = .001
        self.pending_fit = True
        self.drag = None
        self.pointer = None
        self.slice_width = 0
        self.failed_shapes = set()
        self.terrain_project = None
        self.terrain_region = None
        self.terrain_stamps = None
        self.terrain_images = OrderedDict()
        self.projections = OrderedDict()

    def cancel(self):
        self.drag = None
        self.queue_draw()

    def screen(self, u, y):
        return ((u-self.centre[0])*self.zoom+self.get_allocated_width()/2,
                (self.centre[1]-y)*self.zoom+self.get_allocated_height()/2)

    def world(self, x, y):
        return (round((x-self.get_allocated_width()/2)/self.zoom+self.centre[0]),
                round((self.get_allocated_height()/2-y)/self.zoom+self.centre[1]))

    def fit(self):
        if not self.get_mapped() or self.get_allocated_width()<2:
            self.pending_fit=True
            return
        r = self.host.region()
        if r:
            start = getattr(r, self.axis)
            count = r.columns if self.axis == "x" else r.rows
            limits = [(start, 0), (start + count*CELL, r.ceiling)]
        else:
            limits = []
            for sector in layout(self.host.k, self.host.p):
                radius = self.radius(sector)
                limits.extend([(sector[self.axis]-radius, sector["y"]-radius),
                               (sector[self.axis]+radius, sector["y"]+radius)])
        limits.extend((o[self.axis], o["y"]) for o in self.host.scene.values() if self.host.shown(o))
        if not limits:
            limits = [(0, 0)]
        lo, hi = np.min(limits, axis=0), np.max(limits, axis=0)
        self.centre = tuple((lo+hi)/2)
        size = np.array([self.get_allocated_width(), self.get_allocated_height()])
        self.zoom = max(.000001, min((np.maximum(1, size-55) / np.maximum(16384, hi-lo))))
        self.pending_fit = False
        self.queue_draw()

    def frame(self, obj):
        self.centre = (obj[self.axis], obj["y"])
        self.zoom = max(.003, self.zoom)
        self.pending_fit = False
        self.queue_draw()

    def radius(self, row):
        return orbital_radius(row["radius"]) if "sectors" in self.host.p else row["radius"]

    def depth_origin(self):
        obj = self.host.scene.get(self.host.selected) or self.host.scene.get("player")
        return obj[self.depth] if obj else 0

    def in_slice(self, obj):
        return not self.slice_width or abs(obj[self.depth]-self.depth_origin()) <= self.slice_width

    def objects(self):
        return [(key, obj) for key, obj in self.host.scene.items()
                if self.host.shown(obj) and self.in_slice(obj)]

    def displacement(self, x, y):
        _, sx, sy, key, members, origin = self.drag
        u, v = self.world(x, y)
        a, b = self.world(sx, sy)
        du, dy = u-a, v-b
        snap = self.host.snap
        mode = self.host.axis_mode
        if snap:
            if du: du = round((origin[0]+du)/snap)*snap-origin[0]
            if dy: dy = round((origin[1]+dy)/snap)*snap-origin[1]
        return (0 if mode == 2 else du, 0 if mode == 1 else dy)

    def draw(self, widget, cr):
        if not hasattr(self.host, "scene"):
            return False
        if self.pending_fit:
            self.fit()
        w, h = self.get_allocated_width(), self.get_allocated_height()
        palette = self.colours
        colour(cr, palette.background); cr.paint()
        step = spacing(self.host.snap, self.zoom)
        left, top = self.world(0, 0)
        right, bottom = self.world(w, h)
        if self.host.grid_on:
            cr.set_line_width(1)
            for i in range(left//step, right//step+1):
                x, _ = self.screen(i*step, 0)
                colour(cr, palette.axis if i == 0 and palette.axis else
                       palette.major if i%4 == 0 else palette.minor)
                cr.move_to(x, 0); cr.line_to(x, h); cr.stroke()
            for i in range(bottom//step, top//step+1):
                _, y = self.screen(0, i*step)
                colour(cr, palette.axis if i == 0 and palette.axis else
                       palette.major if i%4 == 0 else palette.minor)
                cr.move_to(0, y); cr.line_to(w, y); cr.stroke()
        limits = (left, right, bottom, top)
        band = None
        if self.slice_width:
            origin = self.depth_origin()
            band = (origin - self.slice_width, origin + self.slice_width)
        if self.host.visible["Terrain"]:
            self.draw_bounds(cr)
            if self.host.region():
                self.draw_city(cr, limits, band)
        rows = self.objects()
        positions = {}
        delta = self.displacement(*self.pointer) if self.drag and self.drag[0]=="move" and self.pointer else (0, 0)
        for key, obj in rows:
            du, dy = delta if self.drag and self.drag[0]=="move" and key in self.drag[4] else (0, 0)
            positions[key] = self.screen(obj[self.axis]+du, obj["y"]+dy)
        if self.host.visible["Links"]:
            colour(cr, palette.link); cr.set_line_width(1); cr.set_dash([4, 3])
            for a, b in self.host.links:
                if a in positions and b in positions:
                    cr.move_to(*positions[a]); cr.line_to(*positions[b])
            cr.stroke(); cr.set_dash([])
        # A mesh can cross the viewport or depth slice with its marker outside it.
        selected = self.host.selection
        for key, obj in sorted(self.host.scene.items(), key=lambda row: row[0] in selected):
            if self.host.shown(obj):
                du, dy = delta if self.drag and self.drag[0] == "move" and key in self.drag[4] else (0, 0)
                self.draw_shape(cr, obj, du, dy, key in selected, limits, band)
        ordered = sorted(rows, key=lambda row: row[0] in selected)
        for key, obj in ordered:
            x, y = positions[key]
            if not (-8 < x < w+8 and -8 < y < h+8): continue
            selected = key in self.host.selection
            radius = ui.size(4)
            col = PALETTE[obj.get("kind", "prop")]
            cr.arc(x,y,radius,0,math.tau); colour(cr,col);cr.fill_preserve()
            colour(cr,"#192830");cr.set_line_width(1.4);cr.stroke()
            if selected:
                if palette is not ORIGINAL_ELEVATION:
                    colour(cr, palette.selected)
                cr.arc(x,y,radius+3,0,math.tau);cr.stroke()
        labels = []
        for key,obj in reversed(ordered):
            x,y=positions[key]
            if not (-8<x<w+8 and -8<y<h+8):continue
            selected=key in self.host.selection
            authored=any(key in self.host.p.get(table,{}) for table in ("objects","props","lamps","orbitals"))
            if selected or (self.host.labels_on and authored):
                col=PALETTE[obj.get("kind","prop")]
                label = obj["name"][:38]
                cr.set_font_size(ui.size(10)); width=cr.text_extents(label).width+ui.size(15)
                tx=max(2,min(w-width-2,x+ui.size(10))); ty=max(16,min(h-22,y-3))
                if not selected and any(abs(ty-oy)<ui.size(16) and tx<ox+ow and tx+width>ox for ox,oy,ow in labels):
                    continue
                labels.append((tx,ty,width))
                colour(cr,palette.legend);cr.rectangle(tx,ty-ui.size(12),width,ui.size(16));cr.fill()
                text_at(cr,tx+3,ty,label,ui.size(10),col,selected)
        legend = f"+{self.axis.upper()} right    +Y up"
        if self.host.grid_on:
            legend += f"     Grid {step:,}"
        text_at(cr,8,h-8,legend,ui.size(11),palette.lettering,True)
        return False

    def draw_bounds(self, cr):
        r = self.host.region(); colour(cr, self.colours.bounds); cr.set_line_width(1.2)
        if r:
            start = getattr(r, self.axis); count = r.columns if self.axis=="x" else r.rows
            x, y = self.screen(start, r.ceiling)
            cr.rectangle(x,y,count*CELL*self.zoom,r.ceiling*self.zoom);cr.stroke()
            # Draw the authored coarse-cell floor levels in the visible depth band.
            seen = set()
            for j in range(r.columns*r.rows):
                col, row = j%r.columns, r.rows-1-j//r.columns
                depth = (r.z+(row+.5)*CELL) if self.axis=="x" else (r.x+(col+.5)*CELL)
                if self.slice_width and abs(depth-self.depth_origin()) > self.slice_width+CELL/2:continue
                u = start+(col if self.axis=="x" else row)*CELL
                _, _, level = cell_value(self.host.k,self.host.p,self.host.region_id,j,self.host.regions)
                if (u,level) in seen:continue
                seen.add((u,level))
                a,b = self.screen(u,level*2048);cr.move_to(a,b);cr.line_to(a+CELL*self.zoom,b)
            cr.stroke()
        else:
            for row in layout(self.host.k,self.host.p):
                radius=self.radius(row)
                distance=abs(row[self.depth]-self.depth_origin())
                if self.slice_width and distance>radius+self.slice_width:continue
                x,y=self.screen(row[self.axis],row["y"])
                if "sectors" in self.host.p:
                    cr.new_sub_path();cr.arc(x,y,radius*self.zoom,0,math.tau)
                else:cr.rectangle(x-radius*self.zoom,y-radius*self.zoom,2*radius*self.zoom,2*radius*self.zoom)
                cr.stroke()

    def draw_city(self, cr, limits, band):
        h = self.host
        region = h.region()
        width, height = self.get_allocated_width(), self.get_allocated_height()
        scale = self.get_scale_factor()
        ghost=getattr(getattr(h,"construction",None),"ghosts",None)
        if getattr(self,"terrain_ghost",None)!=ghost or self.terrain_project is not h.p or self.terrain_region != (h.k, h.region_id, region):
            self.terrain_ghost=ghost
            cells = tuple(view_cell(h,i) for i in range(region.columns * region.rows))
            stamps = district_stamps(h.k, region, cells)
            if stamps is not self.terrain_stamps:
                self.terrain_images.clear()
                self.projections.clear()
                self.terrain_stamps = stamps
            self.terrain_region = h.k, h.region_id, region
            self.terrain_project = h.p
        state = (self.zoom, width, height, scale, band)
        pad = min(128, width // 3, height // 3)
        for key in reversed(self.terrain_images):
            view, centre = key
            if view != state:
                continue
            dx = (centre[0] - self.centre[0]) * self.zoom
            dy = (self.centre[1] - centre[1]) * self.zoom
            if (max(abs(dx), abs(dy)) <= pad and
                    all(abs(d * scale - round(d * scale)) < 1e-6 for d in (dx, dy))):
                image = self.terrain_images[key]
                self.terrain_images.move_to_end(key)
                break
        else:
            axis = 0 if self.axis == "x" else 2
            if band not in self.projections:
                self.projections[band] = CityProjection(h.k, self.terrain_stamps, axis, band)
                if len(self.projections) > 4:
                    self.projections.popitem(last=False)
            self.projections.move_to_end(band)
            margin = pad / self.zoom
            left, right, bottom, top = limits
            image = self.projections[band].render(axis, self.centre, self.zoom, width, height, scale,
                pad, (left-margin, right+margin, bottom-margin, top+margin))
            self.terrain_images[state, tuple(self.centre)] = image
            # Keep at most eight recent placements of the camera and 12 MiB per pane.
            while len(self.terrain_images) > 1 and (len(self.terrain_images) > 8 or
                    sum(s.get_stride() * s.get_height() for s in self.terrain_images.values()) > 12 * 1024**2):
                self.terrain_images.popitem(last=False)
            dx = dy = 0
        colour(cr, self.colours.terrain)
        cr.mask_surface(image, round(dx * scale) / scale - pad,
                        round(dy * scale) / scale - pad)

    def draw_shape(self, cr, obj, du, dy, selected, limits, band):
        draw_wire(self, cr, obj, obj[self.axis]+du, obj["y"]+dy, selected, limits,
                  0 if self.axis == "x" else 2, 1, band, obj[self.depth],
                  self.colours.selected if selected else self.colours.mesh)

    def press(self, widget, event):
        self.grab_focus();self.pointer=(event.x,event.y)
        if event.button in (2,3):
            self.drag=("pan",event.x,event.y,self.centre);return True
        if event.button != 1:return False
        if self.host.tool!="Select":
            self.host.notice("Place in Plan or 3D. Choose Select to move existing objects in elevation.")
            return True
        hits=[]
        for key,obj in self.objects():
            if self.host.locked[self.host.layer(obj)]:continue
            x,y=self.screen(obj[self.axis],obj["y"]);dist=math.hypot(x-event.x,y-event.y)
            if dist<=ui.size(12):hits.append((dist,key!=self.host.selected,abs(obj[self.depth]-self.depth_origin()),key))
        if not hits:
            if not event.state&ui.SHIFT:self.host.select(None)
            return True
        key=min(hits)[-1]
        if event.state&ui.SHIFT:
            self.host.pick_object(key,True);return True
        self.host.select_many([k for k in self.host.selection if k!=key]+[key] if key in self.host.selection else [key])
        obj=self.host.scene[key]
        self.drag=("move",event.x,event.y,key,self.host.selection,(obj[self.axis],obj["y"]))
        return True

    def motion(self, widget, event):
        self.pointer=(event.x,event.y)
        if self.drag and self.drag[0]=="pan":
            _,sx,sy,centre=self.drag
            self.centre=(centre[0]+(sx-event.x)/self.zoom,centre[1]+(event.y-sy)/self.zoom)
        u,y=self.world(event.x,event.y)
        self.host.coords.set_text(f"{self.axis.upper()} {u:,}    Y {y:,}")
        if self.drag:
            self.queue_draw()
        return True

    def release(self, widget, event):
        if self.drag and self.drag[0]=="move" and event.button==1:
            _,sx,sy,key,members,_=self.drag
            if members==self.host.selection and math.hypot(event.x-sx,event.y-sy)>3:
                du,dy=self.displacement(event.x,event.y)
                self.drag=None
                self.host.translate(du if self.axis=="x" else 0,dy,du if self.axis=="z" else 0)
        self.cancel();return True

    def zoom_by(self, event, delta):
        if delta:
            before=self.world(event.x,event.y)
            self.zoom=max(.000001,min(.07,self.zoom*1.23**(-delta)))
            after=self.world(event.x,event.y)
            self.centre=tuple(c+b-a for c,b,a in zip(self.centre,before,after));self.queue_draw()
        return True
