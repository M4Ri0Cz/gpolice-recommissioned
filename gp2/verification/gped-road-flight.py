"""Short native Play trials on generated City roads. Run via gped-tools-private.sh."""
from copy import deepcopy
import json
from pathlib import Path
import os
import shutil
import subprocess
import sys
import tempfile
from threading import Event


from build import compile_project, launch_spec
from custom_maps import new_map
from construction import write, fresh
from project import save, load
from media import ROOT
from road_routes import prove

home=Path.home()
assert os.environ["SDL_AUDIODRIVER"]=="dummy" and Path(os.environ["WOJ_CONFIG"]).parent.parent==home
assert ROOT==home/"gp2" and home.is_relative_to(Path.cwd()/"gp2/.local")
out={}
def space():
    if shutil.disk_usage(home).free<27000000000:
        raise RuntimeError("Need at least 25 GiB free")

def build(p,mode,nums,variant=0):
    result=prove(p,["0/"+str(i) for i in nums],mode,variant,Event())
    for key,(_,turn,y,token) in result["poses"].items():
        write(p,key,json.loads(token),turn,y)
    return result

def trial(name,source,vehicle,pose,controls,points,sheet=False):
    assert len(points)<=24 and max(points)<=3000
    path=home/(name+".pad")
    lines=[]
    last=bits=0
    for t in sorted(set(points)|set(controls)):
        if t>last:
            lines.append(f"run {t-last} {bits:x}")
        if t in points:
            lines.append(f"snap t{t}")
        last,bits=t,controls.get(t,bits)
    path.write_text("\n".join(lines)+"\n")
    p=deepcopy(source)
    p["vehicle"]=vehicle
    p["objects"]["player"].update(zip(("x","y","z","yaw"),pose))
    save(home/(name+".gped"),p)
    with tempfile.TemporaryDirectory(dir=home) as tmp:
        stage=Path(tmp)/"case"
        space()
        compile_project(p,stage)
        frames=stage/"frames"
        frames.mkdir()
        cmd,env=launch_spec(p,stage,path,frames)
        cmd[3:3]=["--resolution","640x480","--windowed","--blur-mode","false"]
        env.update(SDL_VIDEODRIVER="offscreen",SDL_AUDIODRIVER="dummy")
        for key in ("DISPLAY","WAYLAND_DISPLAY"):
            env.pop(key,None)
        space()
        run=subprocess.run(cmd,env=env,capture_output=True,text=True,timeout=100,check=True)
        rows=[s for s in run.stdout.splitlines() if " field " in s and " screen " in s]
        assert len(rows)==len(points)
        paths=[frames/(r.split()[0]+".ppm") for r in rows]
        if sheet:
            subprocess.run(["montage",*paths,"-tile","4x","-geometry","256x192+1+1",home/(name+".jpg")],check=True)
        out[name]=dict(start=pose,vehicle=vehicle,pad=lines,trace=rows)
        print(name,rows[-1],flush=True)
        (home/"road-flight.json").write_text(json.dumps(out,indent=2)+"\n")


def layouts():
    bridge=new_map(width=8,depth=8)
    build(bridge,"Raised crossing",[25,29])
    street=new_map(width=8,depth=8)
    build(street,"Street",[25,29,27,43])
    bend=new_map(width=8,depth=8)
    build(bend,"Street",[25,27,43])
    gate=load(ROOT/"examples/gped/blackout-run.gped")
    for item in gate["lamps"].values():
        item["z"]-=item["z"]%128
    write(gate,"0/26",fresh("W-M1/36"),3,0)
    build(gate,"Motorway",[26,14],0)
    return bridge,street,bend,gate

if __name__=="__main__":
    bridge,street,bend,gate=layouts()
    if sys.argv[-1] in ("roads-network","roads-roundtrip"):
        from custom_maps import CITY
        from districts import add_dome, connect
        from road_routes import approach
        from city_workshop import frame
        p=new_map(width=9,depth=9)
        add_dome(p,CITY,"North",9,6,0,196608,wall=0)
        connect(p,CITY,0,1,0,12288)
        p["script"]="Startup\n  OpenAll\n"
        p["title"]="Crossing study"
        build(p,"Raised crossing",[47,51])
        key,portal=approach(p,"0/40")
        assert key=="0/22"
        build(p,"Motorway",[40,22],3)
        # Link the lower exit of the crossing to a flight approach. The portal
        # itself is protected. This run crosses the wall at world Z 4,718,592.
        p["objects"]["player"].update(x=4116480,y=6000,z=3830000,yaw=0)
        save(home/"crossing-study.gped",p)
        if sys.argv[-1]=="roads-roundtrip":
            # Reach beyond both gate endpoints, then reverse across both.
            fields=[20,150,300,450,600,750,820,950,1070,1160,1220,1280,1340,1460,1580,1700,1820,1940,2060,2180,2300,2420,2540,2660]
            for name,height in (("round-trip",6000),("high-line",45500)):
                trial(name,p,"Havoc",(4116480,height,3830000,0),{20:1,1280:512},fields,True)
            z=[float(l.split()[8]) for l in out["round-trip"]["trace"]]
            assert max(z)>4882432 and z[-1]<4554752
            assert all(" hull 100 " in l for l in out["round-trip"]["trace"])
            sys.exit(0)
        long=[20,100,160,200,250,300,350,400,450,500,550,600,650,700,750,800,850,900,950,1000,1050,1100,1150,1200]
        for name,start in (("under-gate",(4116480,6000,3830000,0)),
                           ("wrong-deck",(4116480,26500,3830000,0)),
                           ("far-gate",(4128768,12288,5030000,32768)),
                           ("over-gate",(4128768,45500,3830000,0))):
            trial(name,p,"Havoc",start,{20:1,1050:512},long,True)
        shut=deepcopy(p)
        shut["script"]="Startup\n  CloseAll\n"
        trial("gate-shut",shut,"Havoc",(4128768,12288,4350000,0),{20:1,525:512},long,True)
        trial("gate-open",p,"Havoc",(4128768,12288,4350000,0),{20:1,525:512},long,True)
        for name,start,turn in (("pilot-turn",(3800000,7000,4134912,16384),81),
                                ("pilot-back",(3991552,7000,3940000,0),65),
                                ("pilot-missed",(3800000,7000,4134912,16384),1)):
            trial(name,street,"Havoc",start,{20:1,210:129 if turn==81 else turn,290:1,410:512},range(20,800,35),True)
        for name,start in (("low-return",(4116480,2048,4350000,32768)),
                           ("low-out",(4116480,2048,3840000,0))):
            trial(name,p,"Rhino",start,{20:1},range(20,780,40),True)
        # Repeat Row 5a with the previous enclosed run on identical frames.
        tunnel=deepcopy(gate)
        for key in ("0/20","0/14"):
            write(tunnel,key,fresh("P-M1/22"),0,0,replace=True)
        fields=(20,70,120,145,170,195,220,245,251,270,295,310,345,395,445,526,580,635)
        for name,y in (("tunnel-low",6000),("tunnel-high",22288)):
            trial(name,tunnel,"Havoc",(4009984,y,3932160,0),{20:1,310:512},fields,True)
    elif sys.argv[-1]=="roads-recover":
        # Run out past the junction and reverse to its near side.
        fields=[20,180,220,250,300,330,360,400,445,480,520,560,600,640,680,720,760,800,840,880,920,960,1000,1040]
        trial("miss-back",street,"Havoc",(3800000,7000,4134912,16384),
              {20:1,300:512,700:0},fields,True)
        workshop=load(ROOT/"examples/gped/motorway-workshop.gped")
        for key in list(workshop["cells"]):
            if key!="0/27":
                from construction import erase
                erase(workshop,key)
        build(workshop,"Motorway",[27,30])
        for label,x,yaw in (("east",4010000,16384),("west",4450000,49152)):
            trial("workshop-"+label,workshop,"Rhino",(x,2048,4116480,yaw),{20:1},range(20,700,30),True)
        for label,x,z,yaw in (("east-lane",4040000,4106240,16384),("west-lane",4480000,4118528,49152)):
            trial(label,workshop,"Rhino",(x,2048,z,yaw),{20:1},range(20,860,40),True)
        original=load(ROOT/"examples/gped/motorway-workshop.gped")
        write(original,"0/25",fresh("P-M1/22"),1)
        for label,x,yaw in (("in",3587696,16384),("inside",3644696,16384),("back",3937696,49152)):
            for y in (6000,11500):
                trial("old-"+label+str(y),original,"Havoc",(x,y,4116480,yaw),
                      {20:1,310:512},(20,70,120,145,170,195,220,245,251,270,295,310,345,395,445,526,580,635),True)
    elif sys.argv[-1]=="roads-upper":
        from construction import erase
        workshop=load(ROOT/"examples/gped/motorway-workshop.gped")
        for key in list(workshop["cells"]):
            if key!="0/27":erase(workshop,key)
        build(workshop,"Upper deck",[27,11])
        build(workshop,"Upper deck",[27,51])
        for name,start in (("raised-north",(4020224,34816,3690000,0)),("raised-south",(4007936,34816,4410000,32768))):
            trial(name,workshop,"Rhino",start,{20:1},range(20,980,40),True)
        four=new_map(width=8,depth=8)
        build(four,"Street",[25,29,27,43,11])
        for name,start,pad in (("cross-right",(3890000,2048,4134912,16384),129),
                               ("cross-left",(3991552,2048,4036000,0),65)):
            trial(name,four,"Rhino",start,{20:1,120:pad,155:1},range(20,440,20),True)
    elif sys.argv[-1]=="roads-drive":
        for name,start in (("east",(3700000,2048,4106240,16384)),("west",(4295500,2048,4118528,49152)),
                           ("south",(3975168,2048,4300000,32768)),("north",(3987456,2048,3956000,0))):
            trial(name,bridge,"Rhino",start,{20:1},range(20,860 if name in ("east","west") else 480,40),True)
        for name,start,pad in (("right",(3890000,2048,4134912,16384),129),
                               ("left",(3991552,2048,4036000,0),65)):
            for kind,project in (("bend",bend),("junction",street)):
                trial(kind+name,project,"Rhino",start,{20:1,120:pad,155:1},range(20,440,20),True)
        for name,start in (("through",(3700000,2048,4134912,16384)),("back",(4295500,2048,4139008,49152))):
            trial(name,street,"Rhino",start,{20:1},range(20,800,40))
    else:
        fields=(20,70,120,145,170,195,220,245,251,270,295,310,345,395,445,526,580,635)
        for name,start in (("gate-low",(4009984,6000,3932160,0)),("gate-high",(4009984,22288,3932160,0)),
                           ("gate-return",(4009984,6000,4260000,32768)),("gate-oblique",(4019984,6000,3932160,65000)),
                           ("missed",(4009984,6000,4040000,0)),("upper",(3987456,45500,4318768,32768))):
            trial(name,gate,"Havoc",start,{20:1,310:0x200},fields,True)
        for name,start in (("low",(3975168,6000,4300000,32768)),("high",(3975168,15500,4300000,32768)),
                           ("upper-west",(3700000,45500,4106240,16384)),("upper-east",(4295500,45500,4118528,49152)),
                           ("opposite",(3987456,6000,3956000,0))):
            trial(name,bridge,"Havoc",start,{20:1,310:0x200},fields,True)
        trial("opened",gate,"Havoc",(4063232,22288,4236448,0),{20:1,665:0},[20,165,270,320,370,420,470,520,665,2265],True)
        trial("closed",gate,"Havoc",(4063232,22288,4236448,0),{20:1,165:0},[20,165,265,1065,2765],True)
