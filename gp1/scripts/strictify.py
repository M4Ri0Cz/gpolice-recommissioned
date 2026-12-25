#!/usr/bin/env python3
"""Turn upstream silently omitted instructions into explicit runtime failures."""
import pathlib,re,json
root=pathlib.Path(__file__).resolve().parents[1]
findings=[]
for p in sorted((root/'generated').glob('recomp_*.c')):
    text=p.read_text()
    if 'ERROR lifting' in text or '/* FAILED */' in text:
        raise SystemExit('Failed lift in '+str(p))
    def replace(m):
        detail=m.group(1)
        findings.append({'file':p.name,'instruction':detail,'address':m.group(2)})
        if 'abort();' in text[max(0,text.rfind('\n',0,m.start())):m.start()]:
            return m.group(0)
        return 'fprintf(stderr,"Unimplemented original instruction '+m.group(2)+' '+detail.replace('"','')+'\\n"); abort(); '+m.group(0)
    changed=re.sub(r'; /\* UNIMPLEMENTED: (.*?) \*/ /\* (0x[0-9A-F]+): .*? \*/',replace,text)
    if changed!=text:p.write_text(changed)
(root/'evidence'/'unsupported-instructions.json').write_text(json.dumps(findings,indent=2)+'\n')
print(f'{len(findings)} unsupported occurrences made fatal; some are likely false code boundaries')
