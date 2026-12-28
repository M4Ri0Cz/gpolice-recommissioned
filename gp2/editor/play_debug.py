"""Read the private test's latest native evidence and link event numbers to source."""
import importlib.util
import json
import os
import struct
from pathlib import Path
from media import PC_ROOT
import players
from script_tools import index


def pc_script_values(observer, sample):
    """Read the owned player's two flag words and its registered Count records."""
    def read_host(address, fmt):
        size = struct.calcsize(fmt)
        data = os.pread(observer.fd, size, address)
        if len(data) != size:
            raise OSError("Short PC mission state read")
        return struct.unpack(fmt, data)

    memory, = read_host(observer.pointer_address, "<Q")
    if not memory:
        raise ValueError("PC guest memory is unavailable")

    def guest(address, fmt):
        if not 0 < address <= 2**32 - struct.calcsize(fmt):
            raise ValueError("Invalid PC guest address")
        return read_host(memory + address, fmt)

    # 00464ee4 allocates {next, signed remaining, event}; TimeActivated also
    # uses this list. 00464f90 decrements a matching owner's remaining value.
    owners = {int(e["event"],16): str(e["index"]) for e in sample["mission_events"]
              if e["condition"] == 13 and e["active"] == 1}
    head, flags = guest(0x50a774, "<IQ")
    count, = guest(0x5321ec, "<I")
    if count > 512:
        raise ValueError("PC counter list exceeds the mission event limit")
    counts = {}
    node = head
    seen = set()
    for _ in range(count):
        if not node or node in seen:
            raise ValueError("PC counter list changed")
        seen.add(node)
        node, remaining, owner = guest(node, "<IiI")
        if owner in owners:
            counts.setdefault(owners[owner], remaining)
    if node or guest(0x50a774, "<I")[0] != head or guest(0x5321ec, "<I")[0] != count:
        raise ValueError("PC counter list changed")
    if (guest(0x5321e8, "<I")[0] != int(sample["mission_root_5321e8"],16)
            or guest(0x531314, "<I")[0] != int(sample["player_pointer_531314"],16)):
        raise ValueError("PC mission changed while sampling")
    return {"flags": flags, "counts": counts}


class PlayDebug:
    def __init__(self,project):
        self.role=players.target(project)
        self.game="gp1" if self.role=="gp1" else "gp2"
        self.observed=None
        self.lines=index(project["script"])[2] if project["logic"]=="custom" else {}
        self.data={}
        self.note="Waiting for the native mission."
        self.observer=None

    def sample(self,pid,folder):
        try:
            if not self.observed:
                if not pid:
                    return
                if Path("/proc/self/exe").exists():
                    actual=Path(f"/proc/{pid}/exe")
                    expected=players.binary(self.role)
                    if not actual.samefile(expected):
                        return  # Python is still preparing this private run.
                    self.observed=(pid,actual.resolve().name)
                elif not (folder/"built").exists():
                    return
            if self.game=="gp2":
                path=folder/"mission-state.json"
                if path.exists():self.data=json.loads(path.read_text())
                return
            if self.observer is False:return
            if self.observer is None:
                if not Path("/proc").is_dir():
                    self.note="PC observer requires a supported Linux player."
                    self.observer=False
                    return
                binary=players.binary(self.role).resolve()
                if Path(f"/proc/{pid}/exe").resolve()!=binary:return
                path=PC_ROOT/"scripts/observe_native.py"
                spec=importlib.util.spec_from_file_location("gped_pc_observer",path)
                mod=importlib.util.module_from_spec(spec)
                try:
                    spec.loader.exec_module(mod)
                    self.observer=mod.NativeObserver(pid,binary)
                except (ValueError,OSError,ImportError) as exc:
                    self.observer=False;self.note=f"PC player observer unavailable: {exc}";return
            sample=self.observer.read()
            if (not sample or not sample.get("mission_root_stable")
                    or sample.get("player_pointer_531314")=="0x0" or not sample.get("mission_events")):
                return
            masks=[int(sample[name],16) for name in ("objectives_shown_5321b4","objectives_completed_5321b8","objectives_failed_5321ac")]
            objectives={str(i+1):max(j for j,mask in enumerate(masks,1) if mask & 1<<i)
                        for i in range(32) if any(mask & 1<<i for mask in masks)}
            events=sample["mission_events"]
            self.data={"armed":[e["index"] for e in events if e["active"]==1],
                       "latched":[e["index"] for e in events if e["active"]==255],"objectives":objectives,
                       **pc_script_values(self.observer,sample)}
        except (OSError,ValueError,KeyError):
            pass  # A PC scene transition can coincide with the sample.

    def close(self):
        if self.observer:self.observer.close()
        self.observer=None


def show(host):
    from gi.repository import Gtk,GLib
    from widgets import dialog,dialog_body,pack,label,pad,script_dialog
    trace=host.debug
    if trace is None:
        host.notice("Launch a playtest to inspect its mission state.");return
    d=dialog("Mission debugger",host,690,440)
    body=pad(dialog_body(d),12);body.set_spacing(9)
    summary=pack(body,label(""))
    select=pack(body,Gtk.ComboBoxText())
    detail=pack(body,label(""))
    jump=d.add_button("Edit selected event",Gtk.ResponseType.OK)
    previous=None
    def refresh():
        nonlocal previous
        data=trace.data
        if not data:summary.set_text(trace.note);jump.set_sensitive(False);return True
        stats={1:"active",2:"complete",3:"failed"}
        rows=[f"Objective {k} · {stats.get(v,v)}" for k,v in data["objectives"].items()]
        if "flags" in data:
            flags=[str(i) for i in range(64) if data["flags"] & 1<<i]
            rows.append("Set flags   "+(", ".join(flags) or "none"))
        if "result" in data:rows.insert(0,"Mission   "+("in progress","success","failure")[data["result"]])
        if "variables" in data:
            rows.append("Mission variables   "+"    ".join(f"@var{i}  "+(f"record {v}" if v>=0 else "unset")
                                                          for i,v in enumerate(data["variables"],1)))
        summary.set_text("\n".join(rows) or "Waiting for an objective.")
        armed=data.get("armed",[]);fired=data.get("recent",data.get("latched",[]))
        ids=sorted(set(trace.lines)|set(armed)|set(fired))
        if previous!=ids:
            prev=select.get_active_id();select.remove_all()
            for e in ids:select.append(str(e),f"{e}   {trace.lines.get(e,(0,'event'+str(e)))[1]}")
            if prev is None or not select.set_active_id(prev):
                select.set_active_id(str((fired or armed or ids or [0])[-1]))
            previous=ids
        current=select.get_active_id()
        if current is None:return True
        e=int(current);line,name=trace.lines.get(e,(0,f"event{e}"))
        status="armed" if e in armed else "idle"
        if e in fired:status+=" · fired"
        count=data.get("counts",{}).get(current)
        if count is not None:status+=f" · remaining count {count}"
        detail.set_text(f"{name}   {status}"+(f"   ·   source line {line}" if line else "")+
                        "\nArmed   "+(", ".join(trace.lines.get(i,(0,f"event{i}"))[1] for i in armed) or "none")+
                        ("\nLast events   " if "recent" in data else "\nFired event slots   ")+
                        (", ".join(trace.lines.get(i,(0,f"event{i}"))[1] for i in fired) or "none"))
        jump.set_sensitive(host.p["logic"]=="original" or bool(line))
        return True
    timer=GLib.timeout_add(400,refresh);refresh();d.show_all();answer=d.run()
    GLib.source_remove(timer);event=select.get_active_id();d.destroy()
    if answer==Gtk.ResponseType.OK and event is not None:
        e=int(event)
        if host.child:host.stop();host.poll()
        if host.p["logic"]=="original":
            from stock_events import dialog as stock
            stock(host,f"event{e}/");return
        _,name=trace.lines.get(e,(0,""))
        current=index(host.p["script"])[2]
        line=next((n for n,key in current.values() if key==name),0)
        script_dialog(host,line=line)
