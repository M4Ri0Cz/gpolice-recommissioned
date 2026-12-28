#!/usr/bin/env python3
"""Prepare private contributor inputs and File API queries; never import game media."""
import argparse,ast,hashlib,json,subprocess,sys
from pathlib import Path

def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def prepare(font):
    gp2=Path(__file__).resolve().parents[1];root=gp2.parent;font=font.resolve()
    if not font.is_file():raise ValueError('Supply a local TrueType font; no font is downloaded.')
    tree=ast.parse((gp2/'tools/bundle-first-game-cockpit.py').read_text(encoding='utf-8'))
    pin=next(ast.literal_eval(n.value) for n in tree.body if isinstance(n,ast.Assign) and any(isinstance(t,ast.Name) and t.id=='EXTENSION_SHA256' for t in n.targets))
    path=root/'gp1/assets/cockpit/extension.json';before=path.read_bytes()
    receipt=root/'windows-source-inputs.json'
    if receipt.is_file() and not (root/'.git').exists():
        inputs=json.loads(receipt.read_text(encoding='utf-8'))['local_inputs_sha256']
        if inputs.get(path.relative_to(root).as_posix())!=pin:
            raise ValueError('Hydrated cockpit receipt differs from the original importer pin.')
        canonical=before
    else:
        canonical=subprocess.check_output(['git','-C',str(root),'show','HEAD:gp1/assets/cockpit/extension.json'])
    if hashlib.sha256(canonical).hexdigest()!=pin:raise ValueError('Source Git blob differs from the original importer pin.')
    if before!=canonical:
        if before.replace(b'\r\n',b'\n')!=canonical:raise ValueError('Edited extension refused; no hash bypass or unrelated JSON normalization.')
        path.write_bytes(canonical)
    names=['shared/SettingsFont.bin','gp1/src/SettingsTitles.bin',*[f'gp2/assets/fonts/{n}.ttf' for n in
        ('GPMapKim','GPHudMaz','GPHUDSegmentDigits','GPBriefingWide','GPInterfaceCondensed','GPAngularTest','GPMissionHeading')]]
    existing={n:sha(root/n) for n in names if (root/n).is_file()}
    subprocess.run([sys.executable,'-B',str(root/'tools/prepare-contributor-fonts.py'),str(font)],check=True)
    if any(sha(root/n)!=h for n,h in existing.items()):raise ValueError('Existing prepared face changed unexpectedly.')
    from PIL import ImageFont,__version__ as pillow_version
    for n in names:
        if n.endswith('.ttf'):ImageFont.truetype(str(root/n),16)
    here=gp2/'.local/s0';here.mkdir(parents=True,exist_ok=True)
    for config in ('debug','release'):
        query=root/('build/gp2-windows-'+config)/'.cmake/api/v1/query';query.mkdir(parents=True,exist_ok=True);(query/'codemodel-v2').write_bytes(b'')
    record={'font_source':str(font),'font_source_sha256':sha(font),'pillow_version':pillow_version,
        'generator':'tools/prepare-contributor-fonts.py','generator_sha256':sha(root/'tools/prepare-contributor-fonts.py'),
        'retained_inputs':existing,'files':{n:sha(root/n) for n in names+['gp1/assets/cockpit/extension.json']},
        'extension_before_sha256':hashlib.sha256(before).hexdigest(),'extension_canonical_sha256':pin,
        'scope':'Private local font use; no redistribution rights asserted. No game media imported.'}
    output=here/'input-provenance.json';output.write_text(json.dumps(record,indent=2)+'\n',encoding='utf-8');print(output)
    return record
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--font',type=Path,required=True);a=p.parse_args();prepare(a.font)
