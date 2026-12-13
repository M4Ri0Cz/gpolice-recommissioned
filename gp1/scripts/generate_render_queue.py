#!/usr/bin/env python3
"""Generate src/render/render_queue_gl.inc, the render thread's OpenGL stubs.

The renderer calls OpenGL only through function pointers listed in four
X-macros: GL_FUNCTIONS and GL32_FUNCTIONS in src/render/native_render.c,
LEGACY_FUNCTIONS and LEGACY_ARRAY_FUNCTIONS in src/render/legacy_render.inc.
For every entry this script writes

  * real_<p>_<Name>, the driver's entry point, captured when the render
    thread starts;
  * exec_<p>_<Name>, which the render thread runs for a recorded call;
  * rec_<p>_<Name>, which the game thread calls instead of the driver.

Each function takes one policy (POLICY below):

  async  no result and only value arguments: the arguments are recorded and
         the call returns at once. A pointer argument in this class is a
         buffer offset, recorded as a value (VertexAttribPointer,
         DrawElements on the renderer's bound buffers).
  copy   no result; one input array is copied into the command, so the
         caller may reuse its memory at once. An array of unknown size or
         larger than Q_INLINE_MAX runs as a sync call instead.
  sync   a result, an output array or a rare input array: the game thread
         publishes everything recorded, the render thread runs the call with
         the caller's own arguments, and the game thread waits for it.

Names in SPECIAL get the generated stub under recgen_<p>_<Name>; the
hand-written rec_<p>_<Name> in render_queue.inc wraps it (constant caches,
the texture name pool, the legacy client arrays, state tracking).

The output is committed. Run this script again after changing any of the
four lists; it refuses a function without a policy. Usage:

  python3 -B scripts/generate_render_queue.py [--check]

--check compares the generated text with the committed file and exits 1
when they differ. See docs/RENDER-THREAD.md.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
RENDER = ROOT / 'src/render/native_render.c'
LEGACY = ROOT / 'src/render/legacy_render.inc'
OUT = ROOT / 'src/render/render_queue_gl.inc'

# (policy, copy argument index, byte-count expression over a0..aN)
COPY = {
    'BufferData': (2, 'a2?(size_t)a1:0'),
    'TexImage2D': (8, 'a8?q_image_bytes(a3,a4,a6,a7):0'),
    'TexSubImage2D': (8, 'a8?q_image_bytes(a4,a5,a6,a7):0'),
    'UniformMatrix3fv': (3, 'a1>0?(size_t)a1*9*sizeof(GLfloat):0'),
    'DrawBuffers': (1, 'a0>0?(size_t)a0*sizeof(GLenum):0'),
    'DeleteVertexArrays': (1, 'a0>0?(size_t)a0*sizeof(GLuint):0'),
    'DeleteBuffers': (1, 'a0>0?(size_t)a0*sizeof(GLuint):0'),
    'DeleteTextures': (1, 'a0>0?(size_t)a0*sizeof(GLuint):0'),
    'DeleteFramebuffers': (1, 'a0>0?(size_t)a0*sizeof(GLuint):0'),
    'DeleteRenderbuffers': (1, 'a0>0?(size_t)a0*sizeof(GLuint):0'),
    'Color4ubv': (0, '4'),
    'Fogfv': (1, '(a0==GL_FOG_COLOR?4:1)*sizeof(GLfloat)'),
}
# Pointer arguments that are offsets into a bound buffer object.
OFFSET = {'VertexAttribPointer', 'DrawElements'}
# Calls that must complete before the game thread continues even without a
# result (a measured GPU wait) or whose input arrays are only used rarely.
SYNC = {'Finish', 'ShaderSource', 'BindAttribLocation', 'BindFragDataLocation',
        'VertexPointer', 'TexCoordPointer', 'ColorPointer', 'DrawRangeElements'}
SPECIAL = {'GetError', 'GetIntegerv', 'GetUniformLocation', 'GenTextures', 'LinkProgram',
           'DeleteProgram', 'Enable', 'Disable', 'PixelStorei', 'DrawRangeElements'}


def entries(text, macro):
    m = re.search(r'#define\s+' + macro + r'\(X\)((?:.*\\\n)*.*\n)', text)
    if not m:
        raise SystemExit(f'{macro} not found')
    body = m.group(1).replace('\\\n', ' ')
    out = []
    for ret, name, args in re.findall(r'X\(\s*([^,]+?)\s*,\s*(\w+)\s*,\s*\(([^)]*)\)\s*\)', body):
        types = [] if args.strip() == 'void' else [a.strip() for a in args.split(',')]
        out.append((ret.strip(), name, types))
    return out


def policy(name, ret, types):
    if name in COPY:
        return 'copy'
    if name in SYNC:
        return 'sync'
    if ret != 'void':
        return 'sync'
    pointers = [t for t in types if '*' in t]
    if not pointers:
        return 'async'
    if name in OFFSET:
        return 'async'
    if any('const' not in t for t in pointers):
        return 'sync'  # an output array: Get*, Gen*, ReadPixels
    raise SystemExit(f'gl{name}: no recording policy for pointer arguments {pointers}; add it to {Path(__file__).name}')


def struct_fields(types, skip=None):
    return ''.join(f'{t} a{i};' for i, t in enumerate(types) if i != skip)


def emit(prefix, ret, name, types):
    p = f'{prefix}_{name}'
    params = ','.join(f'{t} a{i}' for i, t in enumerate(types)) or 'void'
    call = ','.join(f'c->a{i}' for i in range(len(types)))
    kind = policy(name, ret, types)
    stub = f'recgen_{p}' if name in SPECIAL else f'rec_{p}'
    tag = f'"gl{name}"'
    lines = [f'/* gl{name}: {kind} */']
    if kind == 'async':
        if types:
            lines.append(f'typedef struct {{{struct_fields(types)}}} q_args_{p};')
            lines.append(f'static void exec_{p}(void *v){{q_args_{p} *c=v;real_{p}({call});}}')
            assign = ''.join(f'c->a{i}=a{i};' for i in range(len(types)))
            lines.append(f'static void APIENTRY {stub}({params}){{q_args_{p} *c=q_alloc(exec_{p},sizeof *c,0,NULL);{assign}q_commit();}}')
        else:
            lines.append(f'static void exec_{p}(void *v){{(void)v;real_{p}();}}')
            lines.append(f'static void APIENTRY {stub}(void){{q_alloc(exec_{p},0,0,NULL);q_commit();}}')
    elif kind == 'copy':
        k, expr = COPY[name]
        lines.append(f'typedef struct {{{struct_fields(types)}}} q_args_{p};')
        lines.append(f'static void exec_{p}(void *v){{q_args_{p} *c=v;real_{p}({call});}}')
        assign = ''.join(f'c->a{i}=a{i};' for i in range(len(types)) if i != k)
        sync_assign = ','.join(f'a{i}' for i in range(len(types)))
        # An unknown size or an array larger than Q_INLINE_MAX runs as a sync
        # call with the caller's own array instead of being copied.
        lines.append(
            f'static void APIENTRY {stub}({params}){{size_t n={expr};'
            f'if(n>Q_INLINE_MAX){{q_args_{p} s={{{sync_assign}}};q_sync(exec_{p},&s,{tag});return;}}'
            f'void *copy=NULL;q_args_{p} *c=q_alloc(exec_{p},sizeof *c,n,&copy);{assign}'
            f'if(n)memcpy(copy,a{k},n);c->a{k}=n?copy:a{k};q_commit();}}')
    else:  # sync
        fields = struct_fields(types) + ('' if ret == 'void' else f'{ret} result;')
        if not fields:
            fields = 'int unused;'
        lines.append(f'typedef struct {{{fields}}} q_args_{p};')
        result = '' if ret == 'void' else 'c->result='
        lines.append(f'static void exec_{p}(void *v){{q_args_{p} *c=v;{result}real_{p}({call});}}')
        init = ','.join(f'a{i}' for i in range(len(types))) or '0'
        tail = 'return c.result;' if ret != 'void' else ''
        lines.append(f'static {ret} APIENTRY {stub}({params}){{q_args_{p} c={{{init}}};q_sync(exec_{p},&c,{tag});{tail}}}')
    return kind, '\n'.join(lines)


def main():
    check = sys.argv[1:] == ['--check']
    render, legacy = RENDER.read_text(), LEGACY.read_text()
    groups = [('gl', entries(render, 'GL_FUNCTIONS') + entries(render, 'GL32_FUNCTIONS')),
              ('legacy', entries(legacy, 'LEGACY_FUNCTIONS') + entries(legacy, 'LEGACY_ARRAY_FUNCTIONS'))]
    out = ['/* Generated by scripts/generate_render_queue.py from the OpenGL function lists in',
           ' * native_render.c and legacy_render.inc. Do not edit; run the script again.',
           ' * Included by render_queue.inc. See docs/RENDER-THREAD.md. */']
    counts = {}
    for prefix, items in groups:
        for ret, name, types in items:
            out.append(f'static {ret} (APIENTRY *real_{prefix}_{name})({",".join(types) or "void"});')
    for prefix, items in groups:
        for ret, name, types in items:
            if name in SPECIAL:
                out.append(f'static {ret} APIENTRY rec_{prefix}_{name}({",".join(types) or "void"});')
    for prefix, items in groups:
        for ret, name, types in items:
            kind, text = emit(prefix, ret, name, types)
            counts[kind] = counts.get(kind, 0) + 1
            out.append(text)
    # Capture and switch every pointer. The legacy state filter's wrappers are
    # removed before and restored after by the caller.
    out.append('#ifdef GP_LIGHT_PROBE')
    out.append('static int q_light_relocate(void *dst,const void *src,size_t bytes){')
    out.append('q_header *d=dst;const q_header *s=src;memcpy(dst,src,bytes);')
    for prefix, items in groups:
        for ret,name,types in items:
            kind=policy(name,ret,types)
            if kind=='sync':continue
            p=f'{prefix}_{name}'
            out.append(f'if(s->exec==exec_{p}){{')
            if prefix!='gl' or name.startswith(('Delete','Create','Compile','Link')):
                out.append('return 0;')
            elif kind=='copy':
                k,_=COPY[name]
                out.append(f'q_args_{p} *a=(void *)((uint8_t *)d+Q_HEADER);')
                out.append(f'const q_args_{p} *b=(const void *)((const uint8_t *)s+Q_HEADER);')
                out.append(f'uintptr_t ptr=(uintptr_t)b->a{k},base=(uintptr_t)src;')
                out.append(f'if(ptr>=base&&ptr<base+bytes)a->a{k}=(void *)((uint8_t *)dst+ptr-base);else if(ptr)return 0;')
                out.append('return 1;')
            else:out.append('return 1;')
            out.append('}')
    out.append('return s->exec==exec_check; }')
    out.append('#endif')
    for prefix, items in groups:
        cap = ' '.join(f'real_{prefix}_{n}={prefix}_{n};' for _, n, _ in items)
        rec = ' '.join(f'if(real_{prefix}_{n}){prefix}_{n}=rec_{prefix}_{n};' for _, n, _ in items)
        direct = ' '.join(f'{prefix}_{n}=real_{prefix}_{n};' for _, n, _ in items)
        out.append(f'static void q_capture_{prefix}(void){{{cap}}}')
        out.append(f'static void q_record_{prefix}(void){{{rec}}}')
        out.append(f'static void q_direct_{prefix}(void){{{direct}}}')
    names = ','.join(f'{{"gl{n}",(void **)&gl_{n}}}' for _, n, _ in groups[0][1])
    out.append(f'static const struct {{const char *name;void **pointer;}} q_gl_names[]={{{names}}};')
    out.append(f'/* {sum(len(i) for _, i in groups)} functions: ' +
               ', '.join(f'{v} {k}' for k, v in sorted(counts.items())) + ' */')
    text = '\n'.join(out) + '\n'
    if check:
        if OUT.read_text() != text:
            print(f'{OUT} is out of date; run {Path(__file__).name}')
            return 1
        print(f'{OUT.name} is current')
        return 0
    OUT.write_text(text)
    print(f'wrote {OUT.relative_to(ROOT)}: ' + ', '.join(f'{v} {k}' for k, v in sorted(counts.items())))
    return 0


if __name__ == '__main__':
    sys.exit(main())
