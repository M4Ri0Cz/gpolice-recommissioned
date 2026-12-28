"""Per-user GPed library locations. Environment overrides take precedence."""
import json
import os
from pathlib import Path
import tempfile

FIELDS={"gp1_root":"G-Police native port folder","gp1_data":"G-Police PC data folder",
        "gp2_cue":"Weapons of Justice CUE","gp2_binary":"Weapons of Justice native player",
        "custom_binary":"GPed Custom Player"}


from desktop_io import user_directory as xdg


def config_path():
    return xdg("XDG_CONFIG_HOME",".config")/"gped/libraries.json"


def read():
    if os.environ.get("GPED_NO_SETTINGS")=="1":return {}
    try:value=json.loads(config_path().read_text(encoding="utf-8"))
    except FileNotFoundError:return {}
    except (ValueError,OSError):return {}
    return {k:v for k,v in value.items() if k in FIELDS and isinstance(v,str) and v and Path(v).is_absolute()} if isinstance(value,dict) else {}


def save(paths):
    path=config_path();path.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.NamedTemporaryFile("w",dir=path.parent,delete=False,encoding="utf-8") as f:
        temp=Path(f.name)
        try:
            json.dump(paths,f,indent=2);f.write("\n");f.flush();os.fsync(f.fileno())
            f.close();os.replace(temp,path)
        finally:temp.unlink(missing_ok=True)


def configure(host=None,message=None):
    from gi.repository import Gtk
    from widgets import label,pack,pad,dialog_body,ui
    from media import DEFAULT_PC_ROOT,ROOT,DEFAULT_CUE
    ui.install()
    d=Gtk.Dialog(title="Game libraries",transient_for=host,modal=True);ui.fit(d,640,310,host)
    d.add_button("Cancel",Gtk.ResponseType.CANCEL);d.add_button("Save locations",Gtk.ResponseType.OK)
    body=pad(dialog_body(d),14);body.set_spacing(7)
    if message:pack(body,label(str(message)))
    pack(body,label("GPed needs both installed games, including their native players and original libraries."))
    grid=Gtk.Grid(column_spacing=10,row_spacing=7);pack(body,grid)
    paths=read();entries={}
    for i,(k,caption) in enumerate(FIELDS.items()):
        grid.attach(label(caption),0,i,1,1)
        field=Gtk.Entry();field.set_hexpand(True);entries[k]=field
        auto={"gp1_root":str(DEFAULT_PC_ROOT),"gp1_data":"local/oem-disc inside the port",
              "gp2_cue":str(DEFAULT_CUE),"gp2_binary":str(ROOT/"build/woj-native-mission"),
              "custom_binary":str(ROOT/"build/gped-player")}
        field.set_placeholder_text(auto[k]);field.set_text(paths.get(k,""));grid.attach(field,1,i,1,1)
        def browse(_w,key=k,title=caption):
            choose=Gtk.FileChooserDialog(title=title,transient_for=d,action=Gtk.FileChooserAction.SELECT_FOLDER if key.startswith("gp1") else Gtk.FileChooserAction.OPEN)
            choose.add_button("Cancel",Gtk.ResponseType.CANCEL);choose.add_button("Choose",Gtk.ResponseType.OK)
            if choose.run()==Gtk.ResponseType.OK:entries[key].set_text(choose.get_filename())
            choose.destroy()
        b=Gtk.Button.new_with_label("Browse…");b.connect("clicked",browse);grid.attach(b,2,i,1,1)
    feedback=pack(body,label("Blank fields use the detected locations. Changes apply when GPed reopens."))
    d.show_all()
    while d.run()==Gtk.ResponseType.OK:
        try:
            paths={k:str(Path(w.get_text().strip()).expanduser().resolve()) for k,w in entries.items() if w.get_text().strip()}
            for key,path in paths.items():
                valid=Path(path).is_dir() if key.startswith("gp1") else Path(path).is_file()
                if not valid:raise ValueError(f"{FIELDS[key]} could not be found.")
            save(paths)
        except (OSError,ValueError) as e:feedback.set_text(str(e));continue
        d.destroy();return True
    d.destroy();return False
