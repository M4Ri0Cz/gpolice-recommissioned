"""Compile GPed's event language to the games' offset-based mission format."""
from dataclasses import dataclass, field
import opcodes
import re
import shlex
import struct
import condition_operands
import pal_action_operands
import shared_action_operands
from operands import LABELS, layout, numeric, special_entities

from media import u16, u32

# Each signature drives diagnostics, the command picker, and serialization.
# e = scene reference, t = named event, o = objective, m = radio, n = integer,
# f = flag, b = any/all selector, d = nonnegative distance/time.
TESTS = {
    "after":(1,"dd"), "within":(4,"eeddd"), "outside":(5,"eeddd"),
    "scanned":(6,"eb"), "contact":(7,"ee"), "destroyed":(10,"eb"),
    "alive":(16,"eb"), "flag-set":(17,"f"), "flag-clear":(18,"f"),
    "gone":(19,"eb"), "inside-dome":(21,"enb"), "outside-dome":(22,"enb"),
    "hull-above":(29,"edb"), "hull-below":(30,"edb"),
    "count":(13,"Td"), "and":(14,"TTT"), "or":(15,"TTT"), "quicktimerelative":(38,"dd"),
    "easy":(35,""), "normal":(36,""), "hard":(37,""),
}
ACTIONS = {
    "arm":(0,"t"), "cancel":(1,"t"), "attack":(2,"ee"), "escort":(3,"ee"),
    "navigate":(4,"ee"), "deploy":(5,"e"), "remove":(6,"e"),
    "radio":(9,"m"), "complete":(10,"o"), "fail":(11,"o"), "win":(12,""),
    "set":(15,"f"), "clear":(16,"f"), "hold":(21,"e"), "drive":(22,"ee"),
    "open-gate":(23,"nn"), "close-gate":(24,"nn"), "open-all":(25,""),
    "close-all":(26,""), "limit-hull":(27,"ed"), "mood":(31,"n"),
    "show":(38,"o"), "incrementcount":(17,"t"), "decrementcount":(18,"t"), "setcount":(19,"td"),
    "deploy-at":(28,"ee"), "clear-events":(34,""), "identify":(40,"e"),
    "join-team":(41,"ee"), "leave-team":(42,"ee"), "camera-move":(43,"eed"),
    "camera-view":(44,"een"), "ambient-light":(45,"dddd"), "directional-light":(46,"dddd"),
    "team-defend":(49,"ee"), "ground-team":(50,"e"), "team-attack":(51,"ee"),
}
TESTS.update(condition_operands.COMMANDS)
ACTIONS.update(shared_action_operands.COMMANDS)
ACTIONS.update(pal_action_operands.COMMANDS)

def signature(game, condition, code, spec):
    if not condition and code == 29:
        return "s" * (17 if game == "gp1" else 15)
    return spec


def operand_module(condition, code):
    if condition:
        return condition_operands
    return shared_action_operands if code < 41 else pal_action_operands


def operand_labels(condition, code, spec):
    hints = operand_module(condition, code).HINTS.get(code)
    if hints and len(hints) == len(spec):
        return hints
    if not condition and code == 29:
        return hints[:len(spec)]
    return tuple(LABELS[c] for c in spec)


def check_operands(condition, code, values):
    check = getattr(operand_module(condition, code), "validate", None)
    if check:
        check(code, values)


# The two games share opcode slots through the end of the PC tables.
SEQUEL_ONLY = {alias for library, limit in ((TESTS, 25), (ACTIONS, 41))
               for alias, (code, _) in library.items() if code >= limit}

def command_lookup(library, names):
    return {names[code].casefold(): alias for alias, (code, _) in library.items()}

CONDITION_ALIASES = command_lookup(TESTS, opcodes.CONDITIONS)
ACTION_ALIASES = command_lookup(ACTIONS, opcodes.ACTIONS)


def statement(line):
    """Normalize the command position only. Scene IDs and text retain their case."""
    words = shlex.split(line, comments=True)
    if not words:
        return words
    head = words[0].casefold()
    if head == "when":
        words[0] = head
        if len(words) >= 3:
            test = words[2].casefold()
            words[2] = CONDITION_ALIASES.get(test, test)
    elif head == "identify" and words[0] != "identify":
        raise ValueError("Identify is a condition. Use MakeScanned for the action")
    elif head == "startup":
        words[0] = "start"
    else:
        if head == "objective" and len(words) >= 2 and words[1].casefold() in ("done", "fail"):
            head += " " + words.pop(1).casefold()
        words[0] = ACTION_ALIASES.get(head, head)
    return words


def unsupported(word, game, condition):
    category = "condition" if condition else "action"
    for code, name in enumerate(opcodes.names("gp2", condition)):
        if word.casefold() == name.casefold():
            if code >= len(opcodes.names(game, condition)):
                return f"{name} requires a sequel kit"
            return f"{name} can be inspected in original missions. Custom operand support is unavailable"
    return f"Unknown {category} {word}"


def command_menu(game):
    """Display name, insertion prefix and operand signature in runtime opcode order."""
    rows = []
    for library, condition in ((TESTS, True), (ACTIONS, False)):
        if condition:
            rows.append(("Startup", "", ""))
        signatures = dict(library.values())
        for code, name in enumerate(opcodes.names(game, condition)):
            if code in signatures:
                rows.append((name, "when event " if condition else "  ", signature(game, condition, code, signatures[code])))
    return rows

IDENT = re.compile(r"[A-Za-z][A-Za-z0-9_-]{0,47}\Z")


def identifier(s):
    if not isinstance(s,str) or not IDENT.fullmatch(s):
        raise ValueError(f"Invalid identifier {s!r}")
    return s


@dataclass
class Event:
    name: str
    test: tuple
    actions: list = field(default_factory=list)


def parse(text, objects, region_count, game="gp2", special=(), *, unified=False):
    events = [Event("deployment",(0,[])), Event("start",(0,[])), Event("handoff",(0,[]))]
    events[0].actions.append((5,["player"]))
    objectives, messages, refs = {}, {}, []
    groups={}
    if unified:
        special = {key for key in special if key in ("@var1", "@var2", "@first", "@second")}
    sight_checks=[]
    selected = None
    started = False
    for lineno,line in enumerate(text.splitlines(),1):
        try:
            words = statement(line)
            if not words: continue
            op, *args = words
            command = op
            def operands(spec, condition):
                labels = operand_labels(condition, code, spec)
                if len(args)!=len(spec):
                    raise ValueError(f"{command} expects {len(spec)} operands ({', '.join(labels)}), received {len(args)}")
                result=[]
                for index, (kind,value,label) in enumerate(zip(spec,args,labels), 1):
                    context = f"{command} operand {index} ({label})"
                    if kind in "ET" and value == "-":
                        result.append(None)
                    elif kind in "eEtmT":
                        if kind in "eE" and value not in objects and value not in groups and value not in special:
                            raise ValueError(f"{context} {value!r} must name an available object or group")
                        if kind not in "eE":
                            if not IDENT.fullmatch(value):
                                raise ValueError(f"{context} {value!r} must be a named {LABELS[kind]}")
                            refs.append((lineno, context, "t" if kind == "T" else kind, value))
                        result.append(value)
                    else:
                        try:
                            n = int(value)
                        except ValueError:
                            raise ValueError(f"{context} {value!r} must be an integer") from None
                        result.append(numeric(kind, n, context, game))
                        if kind=="o": refs.append((lineno,context,kind,n))
                try:
                    check_operands(condition, code, result)
                except ValueError as exc:
                    raise ValueError(f"{command}: {exc}") from None
                return result
            if op=="team":
                if game!="gp2" or len(args)!=1:raise ValueError("team expects one new team ID in a sequel mission")
                key=identifier(args[0])
                if key in groups or key in objects:raise ValueError(f"Duplicate team ID {key!r}")
                groups[key]=[]
            elif op=="group":
                if len(args)<2:raise ValueError("group needs a unique name and at least one actor")
                key=identifier(args[0]);members=args[1:]
                if key in groups or key in objects or len(set(members))!=len(members):raise ValueError("Duplicate group name or member")
                if game=="gp1" and len(members)>5:raise ValueError("PC groups contain up to five actors")
                if any(objects.get(m,{}).get("kind") not in ("actor","player") for m in members):raise ValueError("Groups contain named actors")
                groups[key]=members
            elif op in ("objective","message"):
                if len(args)!=2: raise ValueError(f'{op} needs an ID and quoted text')
                key=int(args[0]) if op=="objective" else identifier(args[0])
                table=objectives if op=="objective" else messages
                if key in table or (op=="objective" and not 1<=key<=32):
                    raise ValueError(f"Duplicate or invalid {op} {key}")
                if not 1<=len(args[1].encode("latin1"))<=240 or any(ord(c)<32 for c in args[1]):
                    raise ValueError("Use 1–240 printable Latin-1 characters")
                table[key]=args[1]
            elif op=="start":
                if args or started: raise ValueError("Use one Startup section")
                started=True; selected=events[1]
            elif op=="when":
                if len(args)<2: raise ValueError("Expected when NAME CONDITION operands")
                name,test,*args=args
                identifier(name)
                if any(e.name==name for e in events): raise ValueError(f"Duplicate event {name}")
                if test not in TESTS: raise ValueError(unsupported(test,game,True))
                code,spec=TESTS[test]
                if unified and code == 8:
                    raise ValueError("Wrecked has no reliable delivery. Use Destroyed for destruction.")
                if unified and code == 38:
                    raise ValueError("Use TimeRelative in seconds for custom maps")
                command=opcodes.CONDITIONS[code]
                spec=signature(game, True, code, spec)
                if game=="gp1" and test in SEQUEL_ONLY:raise ValueError(f"{command} requires a sequel kit")
                if test in ("after","quicktimerelative","every") and len(args)==1:args.append("0")
                if test in ("and","or"):
                    if not 1 <= len(args) <= 3 or all(arg=="-" for arg in args):
                        raise ValueError(f"{test} needs one to three event IDs")
                    args += ["-"] * (3-len(args))
                values=operands(spec, True)
                if unified and code == 2:
                    if not values[1]:
                        raise ValueError("TimeActivated needs a positive duration in seconds")
                    values[1] *= 2
                if (unified or game=="gp1") and code in (11,12):
                    sight_checks.extend((lineno,command,i,v) for i,v in enumerate(values,1))
                if test=="nearest" and not (groups.get(values[0]) or values[0].startswith("@group")):
                    raise ValueError(f"Nearest operand 1 {values[0]!r} must name a declared group")
                if test in ("inside-dome","outside-dome") and not 0<=values[1]<region_count:
                    raise ValueError(f"{command} operand 2 {values[1]} must name a dome in this kit (0..{region_count-1})")
                selected=Event(name,(code,values))
                events.append(selected)
            elif op == "transfer" and unified:
                from custom_maps import ENVIRONMENTS
                if not region_count or len(args) != 2 or args[0] not in ENVIRONMENTS["City"]:
                    raise ValueError("Transfer needs a city vehicle and a waypoint")
                if selected is None or selected is events[1] or objects.get(args[1], {}).get("kind") != "point":
                    raise ValueError("Use Transfer under a when event with a placed waypoint")
                if any(code == "transfer" for code, _ in selected.actions):
                    raise ValueError("Use one Transfer per event")
                selected.actions.append(("transfer", args))
            elif op in ACTIONS:
                if selected is None: raise ValueError("Put actions under Startup or when")
                code,spec=ACTIONS[op]
                command=opcodes.ACTIONS[code]
                spec=signature(game, False, code, spec)
                if game=="gp1" and op in SEQUEL_ONLY:raise ValueError(f"{command} requires a sequel kit")
                if code in getattr(pal_action_operands, "OPTIONAL_TAILS", ()) and len(args) == len(spec)-1:
                    args.append("0")
                values=operands(spec, False)
                if code in (41,42,49) and not (groups.get(values[0])==[] or values[0].startswith("@team")
                                                or values[0] in ("@var1","@var2","@first","@second")):
                    raise ValueError(f"{command} operand 1 {values[0]!r} must name a team")
                if op in ("open-gate","close-gate"):
                    for i,v in enumerate(values,1):
                        if not 0<=v<region_count:raise ValueError(f"{command} operand {i} {v} must name an existing dome")
                if op=="mood" and not 0<=values[0]<=14:raise ValueError(f"{command} operand 1 {values[0]} must be in 0..14")
                if op in ("deploy","remove","hold","limit-hull") and objects.get(values[0],{}).get("kind")=="point":
                    raise ValueError(f"{command} operand 1 {values[0]!r} must name an actor or group")
                if op=="remove" and "player" in groups.get(values[0],[values[0]]):raise ValueError(f"{command} operand 1 {values[0]!r} cannot remove the player")
                if op in ("ambient-light","directional-light"):
                    for i,v in enumerate(values[:3],1):
                        if v>255:raise ValueError(f"{command} operand {i} {v} must be an RGB component in 0..255")
                if op=="camera-view" and not 0<=values[2]<=10:raise ValueError(f"{command} operand 3 {values[2]} must be a camera mode in 0..10")
                if op in ("incrementcount","decrementcount","setcount"):
                    refs.append((lineno,f"{command} operand 1","counter",values[0]))
                selected.actions.append((code,values))
            else: raise ValueError(unsupported(op,game,False))
        except (ValueError,UnicodeError) as exc:
            raise ValueError(f"Script line {lineno}: {exc}") from None
    event_names={e.name for e in events[3:]}
    if sight_checks:
        deployed={"player"}
        for event in events:
            for code,argv in event.actions:
                if code in (5,28):deployed.update(groups.get(argv[0],[argv[0]]))
        for line,name,i,v in sight_checks:
            members=groups.get(v,[v])
            if any(not k.startswith("@") and (objects[k]["kind"] not in ("actor","player") or k not in deployed) for k in members):
                raise ValueError(f"Script line {line}: {name} operand {i} {v!r} needs actors deployed by this mission")
    counter_names={e.name for e in events if e.test[0]==13}
    for line,context,kind,key in refs:
        if kind=="counter" and key not in counter_names:
            raise ValueError(f"Script line {line}: {context} {key!r} must name a Count event")
        if ((kind=="t" and key not in event_names) or (kind=="m" and key not in messages)
            or (kind=="o" and key not in objectives)):
            raise ValueError(f"Script line {line}: {context} {key!r} must name a declared {LABELS[kind]}")
    if not started:raise ValueError("Script needs a Startup section")
    if len(events)>512 or len(messages)>256 or any(len(e.actions)>255 for e in events):
        raise ValueError("Mission exceeds the event, radio or per-event action limit")
    return events,objectives,messages,groups


class Buffer(bytearray):
    def append_record(self, data):
        self.extend(bytes((-len(self))%4))
        pos=len(self)
        self.extend(data)
        return pos

    def words(self, values):
        return self.append_record(struct.pack(f"<{len(values)}i",*values))

    def put(self, fmt, pos, *values):
        struct.pack_into("<"+fmt,self,pos,*values)


PC_OBJECTIVE_LABEL_BYTES = 59  # OEM report rows are 60 bytes including the terminator.
PC_OBJECTIVE_LABEL_WIDTH = 530  # Logical pixels inside the 640-wide PC debrief panel.
# Original briefing face advance, measured from the OEM routine at 0x424ef8.
PC_REPORT_ADVANCE = {
    char: advance for advance, characters in (
        (5, "."), (6, "',;"), (8, " "), (10, "*-IJij"), (11, "%"), (14, "MWmw"),
        (12, "0123456789ABCDEFGHKLNOPQRSTUVXYZabcdefghklnopqrstuvxyz"),
    ) for char in characters
}


def objective_label(game, text):
    if game != "gp1":
        return text
    widths = [PC_REPORT_ADVANCE.get(ch, 0) for ch in text]
    if len(text) <= PC_OBJECTIVE_LABEL_BYTES and sum(widths) <= PC_OBJECTIVE_LABEL_WIDTH:
        return text
    used = 3 * PC_REPORT_ADVANCE["."]
    length = 0
    for width in widths[:PC_OBJECTIVE_LABEL_BYTES - 3]:
        if used + width > PC_OBJECTIVE_LABEL_WIDTH:
            break
        used += width
        length += 1
    return text[:length].rstrip() + "..."


def script_bytes(k, project, objects, actor_models=None):
    """Retain class-private donor records and original resource relocations."""
    unified = project["version"] >= 2
    offsets = k.records
    # The first four native records are the two event references and the
    # camera helpers. Build the remainder from authored placements only.
    if unified:
        from custom_maps import VEHICLES, loadout_row
        from media import kit
        from vehicle_assets import deployment
        def vehicle_record(name):
            data = kit("gp2", VEHICLES[name]).script
            start, _ = deployment(data)
            return data[start:start+80]
        buf = Buffer(k.script[:offsets[4]])
        previous = offsets[3]
        count = 4
        relocs = [r for r in k.reloc(k.script_id) if r < len(buf)]
        buf.put("I", previous, 0)
    else:
        buf = Buffer(k.script)
        relocs = list(k.reloc(k.script_id))
        previous = offsets[-1]
        count = len(offsets)
    next_pc=max(struct.unpack_from("<i",k.script,p+4)[0] for p in offsets)+1
    addresses={}
    for key,o in objects.items():
        source=o.get("template")
        if unified and key == "player":
            p = buf.append_record(vehicle_record(project["vehicle"]))
            buf.put("Ii", p, 0, count)
            relocs.extend(p + offset for offset in (12, 16, 20))
            buf.put("I", previous, p)
            previous = p
            count += 1
        elif key in k.entities:
            p=offsets[source]
        else:
            if o["kind"]=="point":
                record=struct.pack("<iiI3iI",0,-2,1,0,0,0,0)
            else:
                original=offsets[source]
                length=80 if k.game=="gp2" else 68
                record=bytearray(k.script[original:original+length])
                struct.pack_into("<Ii",record,0,0,count if k.game=="gp2" else next_pc)
                next_pc+=1
            p=buf.append_record(record)
            if o["kind"]=="actor":
                relocs.extend(p+r-original for r in k.reloc(k.script_id) if original<=r<original+length)
            buf.put("I",previous,p);previous=p
            count+=1
        if actor_models and key in actor_models:
            buf.put("3I",p+12,*actor_models[key])
        addresses[key]=p
        if o["kind"]=="point":
            buf.put("3i",p+12,o["x"],o["y"],o["z"])
        else:
            buf.put("3iH",p+28,o["x"],o["y"],o["z"],o["yaw"])
    buf.put("H",0,count)
    if project["logic"]=="original":
        from stock_events import apply
        mot=apply(k,project.get("event_edits",{}),buf)
        return bytes(buf),relocs,mot
    from terrain import districts
    special=special_entities(k)
    addresses.update(special)
    events,objectives,messages,groups=parse(project["script"],objects,len(districts(k,project)),k.game,special,unified=unified)
    if unified:
        if project["loadout"]:
            events[1].actions.insert(0, (29, loadout_row(project)))
        for event in events:
            for index, (code, args) in enumerate(event.actions):
                if code != "transfer":
                    continue
                vehicle, point = args
                pose = objects[point]
                at = buf.append_record(vehicle_record(vehicle))
                buf.put("Ii", at, 0, count)
                buf.put("3iH", at+28, pose["x"], pose["y"], pose["z"], pose["yaw"])
                relocs.extend(at + offset for offset in (12, 16, 20))
                buf.put("I", previous, at)
                previous = at
                count += 1
                key = f"@transfer{count}"
                addresses[key] = at
                event.actions[index] = (5, [key])
    for name,members in groups.items():
        ids=[addresses[member] for member in members]
        body=[len(ids),*ids] if k.game=="gp2" else ids+[0]*(5-len(ids))
        record=[0,-1,*body] if members else [0,-5,0,0,0,0,0,0]
        at=buf.words(record);buf.put("I",previous,at)
        previous=at;addresses[name]=at;count+=1
    if count>4096:raise ValueError("Mission exceeds 4096 native object records")
    buf.put("H",0,count)
    msg={}
    for key,text in messages.items():
        string=buf.append_record(text.encode("latin1")+b"\0")
        msg[key]=buf.append_record(struct.pack("<iiHhI",addresses["player"] if k.game=="gp1" else 0,string,0,-1,0))
    mt=buf.words(list(msg.values()) or [0])
    table=buf.words([0]*len(events))
    positions={e.name:buf.append_record(bytes(16)) for e in events}
    for i,e in enumerate(events):
        p=positions[e.name]
        buf.put("I",table+4*i,p)
        act_table=buf.words([0]*max(1,len(e.actions)))
        test,values=e.test
        def resolve_args(code,values,library):
            spec=next((s for n,s in library.values() if n==code),"")
            spec=signature(k.game,library is TESTS,code,spec)
            tables={"e":addresses, "E":addresses, "t":positions, "T":positions, "m":msg}
            result=[]
            for kind,value in zip(spec,values):
                if kind in tables:
                    value=0 if value is None else tables[kind][value]
                result.append(value)
            return layout(spec).pack(*result)
        condition=buf.append_record(resolve_args(test,values,TESTS))
        first=len(buf)
        for j,(code,values) in enumerate(e.actions):
            a=buf.append_record(struct.pack("<i",code)+resolve_args(code,values,ACTIONS))
            buf.put("I",act_table+j*4,a)
        buf.put("HBBIII",p,i,test,len(e.actions),condition,act_table,first)
    buf.put("HH",2,len(messages),len(events))
    buf.put("II",12,mt,table)
    # PC patches each table's entries in place while loading its MOT.
    mot=Buffer(bytes(12))
    english=mot.words([0]*32)
    secondary=mot.words([0]*32) if k.game=="gp1" else english
    extra=mot.words([0]*32)
    mot.put("III",0,english,secondary,extra)
    empty=mot.words([0]) if k.game=="gp1" else mot.append_record(b"\0")
    for i in range(32):
        ptr=mot.append_record(objective_label(k.game,objectives[i+1]).encode("latin1")+b"\0") if i+1 in objectives else empty
        mot.put("I",english+i*4,ptr)
        if k.game=="gp1":
            mot.put("I",secondary+i*4,empty)
            mot.put("I",extra+i*4,empty)
    buf.extend(bytes((-len(buf))%4))
    return bytes(buf),relocs,bytes(mot)
