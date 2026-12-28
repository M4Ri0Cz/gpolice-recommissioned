#!/usr/bin/env python3
"""Read-only S0 graph/canonical-input contract; never imports media or runs GP2."""
import argparse,ast,hashlib,json,re
from pathlib import Path

def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def check(build,provenance=None):
    build=build.resolve();gp2=Path(__file__).resolve().parents[1];root=gp2.parent
    cache={}
    for line in (build/'CMakeCache.txt').read_text(encoding='utf-8').splitlines():
        if line and not line.startswith(('#','//')) and '=' in line and ':' in line.split('=',1)[0]:
            key,value=line.split('=',1);cache[key.split(':',1)[0]]=value
    for key in ('GP2_BUILD_REFERENCE','GP2_BUILD_GPED_PREVIEW','VCPKG_MANIFEST_INSTALL'):
        if cache.get(key)!='OFF':raise ValueError(key+' must be explicitly OFF')
    if cache.get('BUILD_TESTING')!='ON':raise ValueError('S0 requires its enabled test registration')
    if cache.get('CMAKE_CXX_COMPILER_TARGET')!='x86_64-w64-windows-gnu':raise ValueError('Wrong Windows compiler target')
    if Path(cache['VCPKG_MANIFEST_DIR']).resolve()!=gp2:raise ValueError('GP2 must use its own dependency manifest')
    reply=build/'.cmake/api/v1/reply';indices=list(reply.glob('index-*.json'))
    if not indices:raise ValueError('Missing File API reply: prepare inputs/query before configure.')
    index=json.loads(max(indices,key=lambda p:p.stat().st_mtime_ns).read_text(encoding='utf-8'))
    model=json.loads((reply/index['reply']['codemodel-v2']['jsonFile']).read_text(encoding='utf-8'))
    targets={t['name']:json.loads((reply/t['jsonFile']).read_text(encoding='utf-8')) for t in model['configurations'][0]['targets']}
    if any(n in targets for n in ('woj-recommissioned','gped-preview')):raise ValueError('Reference/editor target unexpectedly exists')
    names={t['id']:n for n,t in targets.items()};pending=['woj-native-mission'];closure=set()
    while pending:
        name=pending.pop()
        if name in closure:continue
        closure.add(name);pending.extend(names[d['id']] for d in targets[name].get('dependencies',[]))
    required={'woj-mission','woj-native-mission'}
    if not required<=closure or not closure<=required|{'woj-monitor-pack'}:raise ValueError('Unexpected native dependency closure: '+str(closure))
    if 'woj-monitor-pack' in closure and targets['woj-monitor-pack']['type']!='UTILITY':raise ValueError('Unexpected monitor generator type')
    if targets['woj-mission']['type']!='STATIC_LIBRARY' or targets['woj-native-mission']['type']!='EXECUTABLE':raise ValueError('Real native targets missing')
    expected=json.loads((gp2/'cmake/s0-native-sources.json').read_text(encoding='utf-8'))['sources']
    actual={n:sorted(s['path'] for s in targets[n]['sources'] if s['path'].endswith('.cpp')) for n in expected}
    if actual!=expected or sum(map(len,actual.values()))!=65:raise ValueError('Native source graph changed from the audited 65 units')
    for n in closure:
        for fragment in targets[n].get('link',{}).get('commandFragments',[]):
            if any(word in fragment['fragment'].lower() for word in ('beetle','psxrecomp','gped','qt6','gtk','-z,defs','--wrap')):raise ValueError('Unsupported native link dependency')
    all_line=next(line for line in (build/'build.ninja').read_text(encoding='utf-8').splitlines() if line.startswith('build all: phony '))
    if 'gped' in all_line or 'recommissioned' in all_line:raise ValueError('Build all pulls in editor/reference')
    importer=ast.parse((gp2/'tools/bundle-first-game-cockpit.py').read_text(encoding='utf-8'))
    pin=next(ast.literal_eval(n.value) for n in importer.body if isinstance(n,ast.Assign) and any(isinstance(t,ast.Name) and t.id=='EXTENSION_SHA256' for t in n.targets))
    extension=root/'gp1/assets/cockpit/extension.json'
    if sha(extension)!=pin or b'\r' in extension.read_bytes():raise ValueError('Cockpit extension is not the exact canonical LF input')
    body=root/'shared/SettingsFont.bin';data=body.read_bytes()
    if len(data)!=104+1024*432 or data[:8]!=b'GPUIF002' or any(not v or v>16 for v in data[8:104]):raise ValueError('Invalid settings atlas')
    files={'shared/SettingsFont.bin':sha(body),'gp1/assets/cockpit/extension.json':pin}
    for n in ('GPMapKim','GPHudMaz','GPHUDSegmentDigits','GPBriefingWide','GPInterfaceCondensed','GPAngularTest','GPMissionHeading'):
        p=gp2/'assets/fonts'/(n+'.ttf');raw=p.read_bytes()
        if len(raw)<256 or raw[:4] not in (b'\0\1\0\0',b'OTTO',b'ttcf'):raise ValueError('Missing/invalid contributor TTF: '+n)
        files[p.relative_to(root).as_posix()]=sha(p)
    if provenance:
        supplied=json.loads(provenance.read_text(encoding='utf-8'))
        if any(supplied['files'].get(n)!=h for n,h in files.items()):raise ValueError('Local input provenance no longer matches')
    generated={n:sha(build/n) for n in ('settings/settings_font_data.h','generated/hud_faces.hpp','generated/config_template.hpp','generated/crt_shaders.hpp')}
    result={'scope':'S0 configure/input contract only; native build/runtime not accepted','configuration':cache['CMAKE_BUILD_TYPE'],
            'native_closure':sorted(closure),'native_cpp_units':65,'all_rule':all_line,'input_sha256':files,'generated_sha256':generated,
            'registered_native_checks':'7 real EXCLUDE_FROM_ALL targets; unbuilt until later stages'}
    print(json.dumps(result,indent=2));return result
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build',type=Path,required=True);p.add_argument('--provenance',type=Path);a=p.parse_args();check(a.build,a.provenance)
