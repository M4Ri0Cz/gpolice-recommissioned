"""Check bounded light-probe captures for a visible thin coloured streak.

A geometry candidate is not an image failure. Test its screen-space span for
colour and contrast against the two neighbouring scanlines, retaining the
longest continuous run. Occlusion can split a line into several runs. This is
an investigation heuristic, not a general image-quality or absence oracle.
Requires Pillow. Input captures must match the logical viewport resolution.
"""
import argparse,json,re
from pathlib import Path
from PIL import Image
PATTERN=re.compile(r'\[light-probe\] frame=(\d+) draw=(\d+) texture=(\d+).*?bbox=([-\d.e+]+),([-\d.e+]+),([-\d.e+]+),([-\d.e+]+)')
def visible_run(image,bbox):
    x0,y0,x1,y1=bbox;horizontal=x1-x0>=y1-y0
    width,height=image.size;pixels=image.load()
    if ((horizontal and (y0<4 or y1>height-4)) or
        (not horizontal and (x0<4 or x1>width-4))):
        return {'axis':'horizontal' if horizontal else 'vertical','longest_coloured_run':0,
                'visible_candidate':False,'excluded_viewport_edge':True}
    lo=max(0,int(x0 if horizontal else y0));hi=min(width if horizontal else height,int(x1 if horizontal else y1)+1)
    cross0=max(3,int(y0 if horizontal else x0)-1)
    cross1=min((height if horizontal else width)-4,int(y1 if horizontal else x1)+2)
    best=0
    for cross in range(cross0,cross1+1):
        run=0
        for at in range(lo,hi):
            rgb=pixels[at,cross] if horizontal else pixels[cross,at]
            a=pixels[at,cross-3] if horizontal else pixels[cross-3,at]
            b=pixels[at,cross+3] if horizontal else pixels[cross+3,at]
            # At least one neighbour must be darker; a thick normal glow
            # cannot qualify solely through its bright centre.
            contrast=max(max(rgb[i]-a[i],rgb[i]-b[i]) for i in range(3))
            hit=max(rgb)>=24 and max(rgb)-min(rgb)>=20 and contrast>=12
            run=run+1 if hit else 0;best=max(best,run)
    return {'axis':'horizontal' if horizontal else 'vertical','longest_coloured_run':best,'visible_candidate':best>=32}
def analyze(log,captures):
    text=Path(log).read_text(errors='replace')
    if '[light-probe] enabled:' not in text and not PATTERN.search(text):
        raise ValueError('No evidence the light probe was active; an empty log is not a pass')
    rows=[]
    for m in PATTERN.finditer(text):
        frame,draw,texture=map(int,m.groups()[:3]);bbox=tuple(map(float,m.groups()[3:]));p=Path(captures)/f'light-{frame:08d}.ppm'
        row={'frame':frame,'draw':draw,'texture':texture,'bbox':bbox,'captured':p.exists()}
        if p.exists():
            with Image.open(p) as im:row.update(visible_run(im.convert('RGB'),bbox))
        rows.append(row)
    return {'geometry_candidates':len(rows),'captured_candidates':sum(r['captured'] for r in rows),
            'image_candidates':sum(r.get('visible_candidate',False) for r in rows),'rows':rows,
            'limit':'Only captured geometry-triggered frames; zero candidates is not all-gameplay acceptance.'}
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--log',type=Path,required=True)
    p.add_argument('--captures',type=Path,required=True);p.add_argument('--output',type=Path,required=True)
    a=p.parse_args();result=analyze(a.log,a.captures);a.output.write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps({k:v for k,v in result.items() if k!='rows'},indent=2))
