"""Build and bake the Remastered weapon-fire assets in Blender (docs/WEAPON-EFFECTS.md).

Run inside Blender, from the gp1 directory:

    blender --background --python scripts/weapon_fx_blender.py -- [--export-only] [--check]

Default: rebuild assets/effects/weapon-fx.blend from scripts/weapon_fx_model.py,
save it, then bake src/render/weapon_fx_assets.h from the saved objects.
--export-only  open the existing .blend (for example after editing a mesh, a
               shape key or a heat attribute by hand) and bake the header from it.
--check        bake in memory and compare with the committed header; writes nothing.

The .blend holds, per asset, one collection; per layer, one mesh object whose
shape keys f00, f01, ... are the animation frames and whose point attributes
heat_00, heat_01, ... are the per-frame heat. An asset whose round layers have
coarser versions for small sizes on screen has them in further collections,
NAME.mid and NAME.far (docs/WEAPON-EFFECTS.md#detail). The header is baked
from those, never from the model directly, so the .blend is the source of the
game's data.
"""
import json
import sys
from pathlib import Path

import bpy
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'scripts'))
import weapon_fx_model as model  # noqa: E402

BLEND = ROOT / 'assets/effects/weapon-fx.blend'
HEADER = ROOT / 'src/render/weapon_fx_assets.h'
SHADES = ['flat', 'orb', 'axis', 'normal']
VIEW_SCALE = 0.001  # original shape units are thousands; shown at 1:1000


def clear():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def palette_material(name, stops):
    mat = bpy.data.materials.new('fx_' + name)
    mat.use_nodes = True
    nodes, links = mat.node_tree.nodes, mat.node_tree.links
    nodes.clear()
    out = nodes.new('ShaderNodeOutputMaterial')
    emit = nodes.new('ShaderNodeEmission')
    ramp = nodes.new('ShaderNodeValToRGB')
    attr = nodes.new('ShaderNodeAttribute')
    attr.attribute_name = 'heat_00'
    elements = ramp.color_ramp.elements
    stops = sorted(stops)[:32]
    while len(elements) < len(stops):
        elements.new(0.5)
    for element, (position, rgb) in zip(elements, stops):
        element.position = position
        element.color = (*[(c / 255.0) ** 2.2 for c in rgb], 1.0)
    links.new(attr.outputs['Fac'], ramp.inputs['Fac'])
    links.new(ramp.outputs['Color'], emit.inputs['Color'])
    links.new(emit.outputs['Emission'], out.inputs['Surface'])
    return mat


def build_scene():
    clear()
    scene = bpy.context.scene
    scene.render.fps = 30
    text = bpy.data.texts.new('weapon_fx_palettes.json')
    text.write(json.dumps({name: [[p, list(rgb)] for p, rgb in stops] for name, stops in model.PALETTE_STOPS.items()}, indent=1))
    materials = {name: palette_material(name, stops) for name, stops in model.PALETTE_STOPS.items()}
    details = [model.build(detail) for detail in range(model.DETAILS)]
    scene.frame_start, scene.frame_end = 0, max(a.frames for a in details[0]) - 1
    versions = []
    for order in range(len(details[0])):
        shape = None
        for detail in range(model.DETAILS):
            asset = details[detail][order]
            counts = [layer.pos.shape[1] for layer in asset.layers]
            if counts != shape:   # a detail that equals the one before it is not stored again
                versions.append((order, detail, asset))
                shape = counts
    for order, detail, asset in versions:
        collection = bpy.data.collections.new(asset.name + ('', '.mid', '.far')[detail])
        scene.collection.children.link(collection)
        collection['fx_order'], collection['fx_frames'], collection['fx_loop'], collection['fx_note'] = order, asset.frames, int(asset.loop), asset.note
        collection['fx_name'], collection['fx_detail'] = asset.name, detail
        for index, layer in enumerate(asset.layers):
            mesh = bpy.data.meshes.new(f'{collection.name}.{layer.name}')
            mesh.from_pydata([tuple(p) for p in layer.pos[0]], [], [tuple(int(i) for i in t) for t in layer.tris])
            mesh.update()
            obj = bpy.data.objects.new(mesh.name, mesh)
            collection.objects.link(obj)
            obj.location = (order * 12.0, detail * 12.0, 0)
            obj.scale = (VIEW_SCALE,) * 3
            obj.data.materials.append(materials[layer.palette])
            obj['fx_layer'], obj['fx_shade'], obj['fx_palette'] = index, layer.shade, layer.palette
            obj['fx_gain'], obj['fx_power'], obj['fx_floor'], obj['fx_bloom'] = float(layer.gain), float(layer.power), float(layer.floor), float(layer.bloom)
            obj['fx_radial'], obj['fx_fade'], obj['fx_centre'] = int(layer.radial), int(layer.fade), list(layer.centre)
            obj['fx_billboard'], obj['fx_extra'], obj['fx_glare'] = int(layer.billboard), int(layer.extra), int(layer.glare)
            obj['fx_inside'] = int(layer.inside)
            obj.shape_key_add(name='Basis', from_mix=False)
            for frame in range(asset.frames):
                key = obj.shape_key_add(name=f'f{frame:02d}', from_mix=False)
                key.data.foreach_set('co', np.asarray(layer.pos[frame], np.float32).ravel())
                for at, value in ((frame - 1, 0.0), (frame, 1.0), (frame + 1, 0.0)):
                    if 0 <= at < asset.frames or (asset.loop and at == asset.frames):
                        key.value = value
                        key.keyframe_insert('value', frame=at)
                key.value = 0.0
                attribute = mesh.attributes.new(f'heat_{frame:02d}', 'FLOAT', 'POINT')
                attribute.data.foreach_set('value', np.asarray(layer.heat[frame], np.float32))
    scene.frame_set(0)
    BLEND.parent.mkdir(parents=True, exist_ok=True)
    bpy.context.preferences.filepaths.save_version = 0    # no weapon-fx.blend1 backup beside the asset
    bpy.ops.wm.save_as_mainfile(filepath=str(BLEND), compress=True)


def read_scene():
    """The layers as numpy arrays, from the open .blend."""
    palettes = json.loads(bpy.data.texts['weapon_fx_palettes.json'].as_string())
    assets = []
    for collection in sorted((c for c in bpy.data.collections if 'fx_order' in c), key=lambda c: (c['fx_order'], c.get('fx_detail', 0))):
        frames, layers = int(collection['fx_frames']), []
        for obj in sorted((o for o in collection.objects if 'fx_layer' in o), key=lambda o: o['fx_layer']):
            mesh = obj.data
            count = len(mesh.vertices)
            pos = np.zeros((frames, count, 3), np.float32)
            heat = np.zeros((frames, count), np.float32)
            for frame in range(frames):
                flat = np.zeros(count * 3, np.float32)
                mesh.shape_keys.key_blocks[f'f{frame:02d}'].data.foreach_get('co', flat)
                pos[frame] = flat.reshape(count, 3)
                mesh.attributes[f'heat_{frame:02d}'].data.foreach_get('value', heat[frame])
            mesh.calc_loop_triangles()
            tris = np.zeros(len(mesh.loop_triangles) * 3, np.int32)
            mesh.loop_triangles.foreach_get('vertices', tris)
            layers.append(dict(name=obj.name.rsplit('.', 1)[1], pos=pos.astype(float), heat=np.clip(heat.astype(float), 0, 1),
                               tris=tris.reshape(-1, 3), shade=obj['fx_shade'], palette=obj['fx_palette'], gain=float(obj['fx_gain']),
                               power=float(obj['fx_power']), floor=float(obj['fx_floor']), bloom=float(obj['fx_bloom']),
                               radial=int(obj['fx_radial']), fade=int(obj['fx_fade']), centre=[float(c) for c in obj['fx_centre']],
                               billboard=int(obj.get('fx_billboard', 0)), glare=int(obj.get('fx_glare', 0)),
                               inside=int(obj.get('fx_inside', 1))))
        assets.append(dict(name=collection.get('fx_name', collection.name), order=int(collection['fx_order']), detail=int(collection.get('fx_detail', 0)),
                           frames=frames, loop=int(collection['fx_loop']), note=collection['fx_note'], layers=layers))
    return palettes, assets


def rows(values, per=32):
    values = [str(int(v)) for v in values]
    return ',\n'.join(','.join(values[i:i + per]) for i in range(0, len(values), per))


def bake():
    palettes, assets = read_scene()
    names = list(palettes)
    out = ['/* Generated by scripts/weapon_fx_blender.py from assets/effects/weapon-fx.blend.',
           ' * Do not edit: change the .blend or scripts/weapon_fx_model.py and bake again',
           ' * (docs/WEAPON-EFFECTS.md#assets). */',
           '#ifndef GP_WEAPON_FX_ASSETS_H', '#define GP_WEAPON_FX_ASSETS_H', '#include <stddef.h>', '#include <stdint.h>',
           'enum { GP_FX_SHADE_FLAT, GP_FX_SHADE_ORB, GP_FX_SHADE_AXIS, GP_FX_SHADE_NORMAL };',
           'enum { GP_FX_LAYER_RADIAL=1, GP_FX_LAYER_FADE=2, GP_FX_LAYER_BILLBOARD=4, GP_FX_LAYER_GLARE=8, GP_FX_LAYER_OUTSIDE=16 };',
           'typedef struct {',
           '    uint16_t vertices,triangles;',
           '    uint8_t shade,palette,flags;',
           '    float gain,power,floor,bloom,scale;',
           '    float radius,centre[3];   /* reach from the centre the orb and axis normals radiate from */',
           '    const int16_t *positions; /* frames x vertices x 3, times scale */',
           '    const uint8_t *heat;      /* frames x vertices */',
           '    const int8_t *normals;    /* frames x vertices x 3 for GP_FX_SHADE_NORMAL, else NULL */',
           '    const uint16_t *indices;  /* triangles x 3 */',
           '} gp_fx_layer;',
           'typedef struct { const char *name; uint16_t frames; uint8_t loop,layers; float radius; const gp_fx_layer *layer; } gp_fx_asset;',
           'enum { ' + ', '.join('GP_FX_PALETTE_' + n.upper() for n in names) + ', GP_FX_PALETTES };',
           'static const uint8_t gp_fx_palettes[GP_FX_PALETTES][256][3]={']
    for name in names:
        table = model.lut([(p, tuple(rgb)) for p, rgb in palettes[name]])
        out.append('{' + ','.join('{%d,%d,%d}' % tuple(int(c) for c in row) for row in table) + '}, /* ' + name + ' */')
    out.append('};')
    summary, stored, tables = [], {}, {}
    for asset in assets:
        entries, suffix = [], ('', '_mid', '_far')[asset['detail']]
        base = next(a for a in assets if a['order'] == asset['order'] and a['detail'] == 0)
        assert (asset['frames'], asset['loop'], len(asset['layers'])) == (base['frames'], base['loop'], len(base['layers'])), asset['name']
        for index, layer in enumerate(asset['layers']):
            tag = f'gp_fx_{asset["name"]}{suffix}_{index}'
            pos, heat, tris = layer['pos'], layer['heat'], layer['tris']
            reach = float(np.abs(pos).max())
            scale = reach / 32767.0 if reach > 0 else 1.0
            assert pos.shape[1] <= 65535 and tris.max() < pos.shape[1]
            # GP_WEAPON_FX_MAX_VERTICES and GP_WEAPON_FX_MAX_INDICES in src/render/weapon_fx.h
            assert pos.shape[1] <= 2048 and tris.size <= 6144, (asset['name'], index, pos.shape[1], tris.size)
            for key in ('shade', 'palette', 'gain', 'power', 'floor', 'bloom', 'radial', 'fade', 'centre', 'billboard', 'glare', 'inside'):
                assert layer[key] == base['layers'][index][key], (asset['name'], index, key)
            normals = 'NULL'
            before = stored.get((asset['order'], index))
            if before and before[1].shape == pos.shape and np.array_equal(before[1], pos) and np.array_equal(before[2], heat) and np.array_equal(before[3], tris):
                tag = before[0]   # this layer is the same at this detail: use the arrays already written
                if layer['shade'] == 'normal':
                    normals = tag + '_n'
            else:
                stored[(asset['order'], index)] = (tag, pos, heat, tris)
                out.append(f'static const int16_t {tag}_p[]={{\n{rows(np.round(pos / scale).ravel())}}};')
                out.append(f'static const uint8_t {tag}_h[]={{\n{rows(np.round(heat * 255).ravel(), 48)}}};')
                if layer['shade'] == 'normal':
                    n = model.vertex_normals(pos, tris)
                    out.append(f'static const int8_t {tag}_n[]={{\n{rows(np.round(n * 127).ravel(), 48)}}};')
                    normals = tag + '_n'
                out.append(f'static const uint16_t {tag}_i[]={{\n{rows(tris.ravel())}}};')
                summary.append((asset['name'] + suffix, layer['name'], pos.shape[1], len(tris), asset['frames']))
            flags = '|'.join(f for f, on in (('GP_FX_LAYER_RADIAL', layer['radial']), ('GP_FX_LAYER_FADE', layer['fade']),
                                             ('GP_FX_LAYER_BILLBOARD', layer['billboard']), ('GP_FX_LAYER_GLARE', layer['glare']),
                                             ('GP_FX_LAYER_OUTSIDE', not layer['inside'])) if on) or '0'
            radius = float(np.linalg.norm(pos - np.asarray(layer['centre']), axis=2).max())
            entries.append('{%d,%d,%s,GP_FX_PALETTE_%s,%s,%.4ff,%.4ff,%.4ff,%.4ff,%.9gf,%.3ff,{%.3ff,%.3ff,%.3ff},%s_p,%s_h,%s,%s_i}' % (
                pos.shape[1], len(tris), 'GP_FX_SHADE_' + layer['shade'].upper(), layer['palette'].upper(), flags,
                layer['gain'], layer['power'], layer['floor'], layer['bloom'], scale, radius, *layer['centre'], tag, tag, normals, tag))
        out.append(f'static const gp_fx_layer gp_fx_{asset["name"]}{suffix}_layers[]={{\n' + ',\n'.join(entries) + '};')
        tables[(asset['order'], asset['detail'])] = f'gp_fx_{asset["name"]}{suffix}_layers'
    bases = [a for a in assets if a['detail'] == 0]
    out.append('enum { ' + ', '.join('GP_FX_ASSET_' + a['name'].upper() for a in bases) + ', GP_FX_ASSETS };')
    out.append('/* Detail 0 near, 1 middle, 2 far: the same asset with its round layers divided less finely. */')
    out.append('enum { GP_FX_DETAILS=%d };' % model.DETAILS)
    out.append('static const gp_fx_asset gp_fx_assets[GP_FX_DETAILS][GP_FX_ASSETS]={')
    for detail in range(model.DETAILS):
        out.append('{')
        for asset in bases:
            # The radius is the near version's for every detail: it bounds them all.
            radius = max(float(np.linalg.norm(l['pos'], axis=2).max()) for l in asset['layers'])
            table = next(tables[(asset['order'], d)] for d in range(detail, -1, -1) if (asset['order'], d) in tables)
            out.append('{"%s",%d,%d,%d,%.3ff,%s}, /* %s */' % (
                asset['name'], asset['frames'], asset['loop'], len(asset['layers']), radius, table, asset['note']))
        out.append('},')
    out += ['};', '#endif', '']
    return '\n'.join(out), summary


def main():
    args = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
    if '--export-only' in args or '--check' in args:
        bpy.ops.wm.open_mainfile(filepath=str(BLEND))
    else:
        build_scene()
        bpy.ops.wm.open_mainfile(filepath=str(BLEND))  # bake from what was saved
    text, summary = bake()
    if '--check' in args:
        if HEADER.read_text() != text:
            print('weapon_fx_assets.h is stale: bake it again')
            sys.exit(1)
        print('weapon_fx_assets.h matches the .blend')
    else:
        HEADER.write_text(text)
    for row in summary:
        print('layer', *row)
    print('header bytes', len(text), 'vertices', sum(r[2] for r in summary), 'triangles', sum(r[3] for r in summary))


main()
