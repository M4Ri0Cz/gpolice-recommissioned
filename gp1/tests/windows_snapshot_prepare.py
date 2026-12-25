"""Exercise the real upstream extractor through the Windows reuse adapter."""
import argparse
import os
from pathlib import Path
import sys
import tempfile
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'scripts'))
from prepare_windows import prepare_snapshot
p=argparse.ArgumentParser();p.add_argument('--exe',type=Path,required=True);p.add_argument('--work',type=Path,required=True);a=p.parse_args()
a.work.mkdir(parents=True,exist_ok=True)
with tempfile.TemporaryDirectory(prefix='snapshot-contract-',dir=a.work) as d:
    root=Path(d);output=root/'profile'/ 'original.gpn';temp=root/'scratch'
    prepare_snapshot(a.exe,output,temp,os.environ.copy())
    manifest=output.with_suffix('.json');paths=[output,manifest]
    before={x:(x.read_bytes(),x.stat().st_mtime_ns) for x in paths}
    prepare_snapshot(a.exe,output,temp,os.environ.copy())
    assert before=={x:(x.read_bytes(),x.stat().st_mtime_ns) for x in paths}
    for damaged in paths:
        damaged.write_bytes(b'preserve this conflicting file')
        conflict={x:x.read_bytes() for x in paths}
        try:prepare_snapshot(a.exe,output,temp,os.environ.copy())
        except ValueError:pass
        else:raise AssertionError('conflict accepted')
        assert conflict=={x:x.read_bytes() for x in paths}
        damaged.write_bytes(before[damaged][0])
    # A Linux-produced sidecar may use LF; valid metadata is reused in place.
    manifest.write_bytes(before[manifest][0].replace(b'\r\n',b'\n'))
    text_before=(manifest.read_bytes(),manifest.stat().st_mtime_ns)
    prepare_snapshot(a.exe,output,temp,os.environ.copy())
    assert text_before==(manifest.read_bytes(),manifest.stat().st_mtime_ns)
    manifest.unlink()
    prepare_snapshot(a.exe,output,temp,os.environ.copy())
    assert manifest.read_bytes()==before[manifest][0] and output.read_bytes()==before[output][0]
    output.unlink();output.mkdir()
    try:prepare_snapshot(a.exe,output,temp,os.environ.copy())
    except ValueError:pass
    else:raise AssertionError('directory accepted')
    assert output.is_dir() and manifest.read_bytes()==before[manifest][0]
    assert not list(temp.iterdir())
print('PASS: fresh snapshot, unchanged reuse, data/manifest conflicts, missing sidecar, directory rejection and private cleanup')
