#!/usr/bin/python3
"""Draw the busiest slot from each donor and every unplaced populated block off screen."""
from pathlib import Path
import sys
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"editor"))
from PySide6.QtWidgets import QApplication
from qt_studio import Studio
from qt_views import ModelPreview
from custom_maps import new_map
from block_library import Index
from block_link import preview
from construction import fresh,snapshot


def run():
    app=QApplication(["private-preview"])
    host=Studio(new_map())
    view=ModelPreview(host,print)
    view.resize(224,192)
    view.show()
    app.processEvents()
    index=Index().build()
    assert not index.errors
    chosen=set()
    for lib in index.fingerprints:
        refs=[(v[2],k) for k,v in index.rows.items() if v[2] and k.startswith(lib+"/")]
        if refs:chosen.add(max(refs)[1])
    print("Libraries",len(chosen),flush=True)
    chosen.update(k for k,v in index.rows.items() if v[2] and not v[1])
    failed=[]
    for n,ref in enumerate(sorted(chosen)):
        try:
            obj=preview(snapshot(fresh(ref)))
            view.set_blocks([(obj,n%4,(0,0,0))])
            image=view.grabFramebuffer()
            assert view.subject and not view.failure and not image.isNull(),view.model_error
            pixels=np.frombuffer(image.constBits(),dtype=np.uint32)
            assert np.any(pixels!=pixels[0]),"Flat colour"
        except Exception as exc:
            print("Review",ref,str(exc),flush=True)
            failed.append(ref)
        if n%10==0:app.processEvents()
    print("Non-uniform rendered frames",len(chosen)-len(failed),"of",len(chosen),flush=True)
    view.close()
    host.close()
    assert not failed

if __name__=="__main__":run()
