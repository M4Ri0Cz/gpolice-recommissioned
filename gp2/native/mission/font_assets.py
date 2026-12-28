"""Fit the user's GP1 remasters to PAL UI coordinates in a shared private cache."""
import errno
from functools import lru_cache
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import tempfile
import unicodedata

from import_lock import lock_exclusive
from disc_assets import ROOT
from frontend_disc import FrontendDisc
from pal_disc import data_track
from presentation_assets import decode_texture

FOLDER = ROOT/'assets/fonts'
SCALE = 4
FACES = dict(body='GPInterfaceCondensed', heading='GPMissionHeading', credit='GPInterfaceCondensed',
             kim='GPMapKim', maz='GPHudMaz', segments='GPHUDSegmentDigits', plot='GPBriefingWide',
             narrow='GPMapKim', bold='GPMapKim', test='GPAngularTest', silver='GPMissionHeading')
# Separate typed cells for characters that have no printable PAL slot. Private
# ids deliberately do not alias the lower segmented strip or its reserved signs.
EXTENSIONS = {'kim':20001, 'maz':20002, 'body':20003, 'plot':20004, 'test':20005, 'bold':20006}


def slots():
    for role, rows in json.loads((FOLDER/'pal-layout.json').read_text()).items():
        for rid,y,h,letters,xs,widths in rows:
            for char,x,w in zip(letters,xs,widths,strict=True):
                yield role,rid,char,(x,y,x+w,y+h)


@lru_cache(maxsize=16)
def face(role):
    from PIL import ImageFont
    return ImageFont.truetype(str(FOLDER/(FACES[role]+'.ttf')),128)


@lru_cache(maxsize=2048)
def lettering(role,text):
    from PIL import Image, ImageFilter, ImageOps
    font=face(role)
    raster,offset=font.getmask2(text,mode='L',anchor='ls')
    image=Image.frombytes('L',raster.size,bytes(raster))
    if role=='bold':
        image=ImageOps.expand(image,border=4).filter(ImageFilter.MaxFilter(9))
        offset=(offset[0]-4,offset[1]-4)
    box=image.getbbox()
    if not box:
        return Image.new('L',(1,1)),0
    return image.crop(box),offset[1]+box[1]


def mask(role,text):
    return lettering(role,text)[0]


def draw_slot(page, original, role, text, rect):
    from PIL import Image, ImageDraw
    x,y,r,b = rect
    crop = original.crop(rect)
    alpha = crop.getchannel('A')
    if role in ('body','heading'):
        # The yellow packing guides on the PAL text pages are not glyph ink.
        alpha.putdata([a if blue>=min(red,green)-16 else 0 for red,green,blue,a in crop.getdata()])
    bounds = alpha.getbbox()
    if text==' ' or not bounds or (role=='kim' and text in '&@'):
        return
    left,top,right,bottom = bounds
    # Use one GP1 baseline per line. PAL source cells can contain antialiasing
    # or descenders from the preceding line at y=0 (particularly e and y).
    # Fitting their entire occupied height would turn lowercase e into a capital.
    metrics={'body':(10,8),'heading':(16,14),'credit':(12,10),'kim':(6,5)}
    dy=top*SCALE
    height=(bottom-top)*SCALE
    if role in metrics:
        baseline,cap_height=metrics[role]
        glyph,above=lettering(role,text)
        ratio=cap_height*SCALE/mask(role,'H').height
        dy=max(0,round(baseline*SCALE+above*ratio))
        height=max(1,min((b-y)*SCALE-dy,round(glyph.height*ratio)))
    size=((right-left)*SCALE,height)
    ink = mask(role,text).resize(size,Image.Resampling.LANCZOS)
    page.paste((0,0,0,0),tuple(i*SCALE for i in rect))
    colour = (0,255,255) if role=='plot' else (249,249,249)
    tile = Image.new('RGBA',size,(*colour,255))
    if role in ('silver','bold','segments'):
        # Retain the authored scan-line finish, including the blue steel tint.
        draw=ImageDraw.Draw(tile)
        for row in range(top,bottom):
            colours=sorted((crop.getpixel((cx,row))[:3] for cx in range(left,right)
                            if alpha.getpixel((cx,row))),key=sum)
            if colours:
                rgb=colours[len(colours)//2]
                draw.rectangle((0,(row-top)*SCALE,size[0]-1,(row+1-top)*SCALE-1),fill=(*rgb,255))
    tile.putalpha(ink)
    page.paste(tile,((x+left)*SCALE,y*SCALE+dy))


def hud_vertical_bounds(role, char, top, bottom, scale):
    # The traced HUD alphabets have uneven overshoots even on flat stems.
    # Align the letter bodies and keep tails, accent marks and punctuation.
    base=unicodedata.normalize('NFD',char)[0]
    if not (base.isascii() and base.isalnum()):
        return top*scale,bottom*scale
    plain,plain_top=lettering(role,base)
    accent_top=(top-plain_top)*scale
    accent_bottom=(bottom-plain_top-plain.height)*scale
    if role=='maz':
        base=base.upper()  # This instrument face uses capitals in both cases.
    cap=5.0*SCALE
    ascender=cap if base not in 'acegmnopqrsuvwxyz' else cap*.70
    if base in 'ijt':
        ascender=cap*.90
    descender=cap*.25 if base in 'gjpqy' else cap*.10 if base=='Q' else 0
    return accent_top-ascender,accent_bottom+descender


def extended_page(role):
    from PIL import Image
    # 16 x 16 independent cells. Baselines follow GP1 face metrics, so an
    # apostrophe remains high and the three dots of an ellipsis remain low.
    cell=8*SCALE
    page=Image.new('RGBA',(16*cell,16*cell),(255,255,255,0))
    cap=mask(role,'H').height
    for code in range(33,256):
        char=bytes((code,)).decode('cp1252',errors='replace')
        supported=(33<=code<=126 or char in '£…’–—' or
                   (code>=192 and len(unicodedata.normalize('NFD',char))==2))
        if not supported:
            char='?'
        glyph,top=lettering(role,char)
        scale=(5.35 if role=='body' else 5.25)*SCALE/cap
        width=min(6*SCALE-2,max(2,round(glyph.width*scale)))
        baseline=6.65 if role=='body' else 6
        if role in ('kim','bold','maz'):
            upper,lower=hud_vertical_bounds(role,char,top,top+glyph.height,scale)
            oy=max(0,min(cell-2,round(baseline*SCALE+upper)))
            height=max(2,min(cell,round(baseline*SCALE+lower))-oy)
        else:
            height=min(cell,max(2,round(glyph.height*scale)))
            oy=max(0,min(cell-height,round(baseline*SCALE+top*scale)))
        ink=glyph.resize((width,height),Image.Resampling.LANCZOS)
        x,y=(code%16)*cell,(code//16)*cell
        colour=(0,255,255,255) if role=='plot' else (255,255,255,255)
        page.paste(colour,(x,y+oy,x+width,y+oy+height),ink)
    return page


def build(disc,path):
    from PIL import Image
    pages={}
    originals={}
    for role,rid,char,rect in slots():
        if rid not in originals:
            group=4864 if rid>=4900 else 1273 if rid>=3800 else 275 if rid==279 else 112
            w,h,rgba=decode_texture(disc,rid,group)
            original=Image.frombytes('RGBA',(w,h),rgba)
            originals[rid]=original
            pages[rid]=original.resize((w*SCALE,h*SCALE),Image.Resampling.NEAREST)
        draw_slot(pages[rid],originals[rid],role,char,rect)
    # A remaster-only minus for signed road speed. This unused lower cell is
    # clear on the PAL disc; leave all occupied special cells intact.
    if originals[4913].crop((24,44,32,57)).getchannel('A').getbbox():
        raise ValueError('Unexpected occupied PAL segmented extension cell')
    dash=mask('segments','-').resize((6*SCALE,2*SCALE),Image.Resampling.LANCZOS)
    pages[4913].paste((248,248,248,255),(25*SCALE,50*SCALE,31*SCALE,52*SCALE),dash)
    # The prompt is a separate blinking overlay on the title photograph.
    prompt=Image.new('RGBA',(64*SCALE,16*SCALE),(255,255,255,0))
    ink=mask('body','press START').resize((61*SCALE,14*SCALE),Image.Resampling.LANCZOS)
    prompt.paste((255,255,255,255),(SCALE,SCALE,62*SCALE,15*SCALE),ink)
    pages[19]=prompt
    for role,rid in EXTENSIONS.items():
        pages[rid]=extended_page(role)
    with path.open('wb') as out:
        out.write(b'WOJFONT3'+struct.pack('<I',len(pages)))
        for rid,page in sorted(pages.items()):
            key=rid+10000 if rid<279 else rid
            out.write(struct.pack('<IHH',key,page.width//SCALE,page.height//SCALE))
            out.write(page.tobytes())


def prepare_fonts(cue, mission):
    from PIL import __version__
    cache=mission.parent.parent/'native-fonts'
    cache.mkdir(exist_ok=True)
    track=data_track(cue).resolve()
    stat=track.stat()
    identity=hashlib.sha256(f'{track}:{stat.st_size}:{stat.st_mtime_ns}:{__version__}'.encode())
    for source in (Path(__file__),Path(__file__).with_name('presentation_assets.py'),*sorted(FOLDER.glob('*'))):
        identity.update(source.read_bytes())
    target=cache/(identity.hexdigest()[:24]+'.bin')
    with (cache/'import.lock').open('a') as lock:
        lock_exclusive(lock)
        with tempfile.TemporaryDirectory(dir=cache) as directory:
            tmp=Path(directory)
            checksum=target.with_suffix('.sha256')
            def digest(path):
                return hashlib.sha256(path.read_bytes()).hexdigest()
            if not target.is_file() or not checksum.is_file() or digest(target)!=checksum.read_text().strip():
                build(FrontendDisc(cue),tmp/'pack')
                (tmp/'checksum').write_text(digest(tmp/'pack')+'\n')
                (tmp/'pack').replace(target)
                (tmp/'checksum').replace(checksum)
            link=mission/'fonts.bin'
            if os.name == 'nt':
                # Stock cache directories do not need symlink privileges.
                if link.is_file() and (os.path.samefile(link, target) or
                                       digest(link)==checksum.read_text().strip()):
                    return target
                staged=tmp/'link'
                try:
                    os.link(target, staged)
                except OSError:
                    shutil.copyfile(target, staged)
                staged.replace(link)
                return target
            if link.resolve()!=target.resolve():
                staged=tmp/'link'
                try:
                    staged.symlink_to(os.path.relpath(target,mission))
                except OSError as exc:
                    if exc.errno not in (errno.EOPNOTSUPP,errno.ENOSYS,errno.EPERM):
                        raise
                    # SMB mounts can expose ordinary files but refuse symlinks.
                    if link.is_file() and digest(link)==checksum.read_text().strip():
                        return target
                    shutil.copyfile(target,staged)
                staged.replace(link)
    return target
