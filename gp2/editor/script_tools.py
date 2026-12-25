"""Index source locations by operand role, including forward declarations."""
from mission import ACTIONS,TESTS,statement


def index(source):
    declarations={}
    uses={}
    event_lines={0:(0,"deployment"),1:(0,"start"),2:(0,"handoff")}
    for number,line in enumerate(source.splitlines(),1):
        try:words=statement(line)
        except ValueError:continue
        if not words:continue
        op=words[0]
        if op=="start":event_lines[1]=(number,"start")
        if op in ("group","team","when","objective","message") and len(words)>=2:
            kind={"group":"e","team":"e","when":"t","objective":"o","message":"m"}[op]
            declarations[(kind,words[1])]=number
        if op=="group":
            args=words[2:];spec="e"*len(args)
        elif op=="when" and len(words)>=3:
            event_lines[len(event_lines)]=(number,words[1])
            spec=TESTS.get(words[2],(0,""))[1];args=words[3:]
        elif op == "transfer":
            args=words[2:];spec="e"
        elif op in ACTIONS:
            spec=ACTIONS[op][1];args=words[1:]
        else:continue
        for kind,value in zip(spec,args):
            if kind in "eEtTmo" and value!="-":
                locations=uses.setdefault((kind.lower(),value),[])
                if not locations or locations[-1]!=number:locations.append(number)
    return declarations,uses,event_lines


# Keep the line index above cheap for the existing script panel and debugger.
# Only Link needs exact source spans.
from dataclasses import dataclass
import re
import shlex

TOKEN = re.compile(r'''(?:[^\s\\'"#]|\\.|'[^']*'|"(?:[^"\\]|\\.)*")+''')


@dataclass(frozen=True)
class Use:
    line: int
    event: str
    command: str
    operand: int
    role: str
    value: str
    span: tuple
    args: tuple
    edit: str = ""
    reason: str = ""

    def replace(self, source, value):
        start, end = self.span
        if self.edit == "insert":
            indent, newline = self.args[1:]
            return source[:start] + newline + indent + "Move " + self.args[0] + " " + value + source[end:]
        if not self.edit:
            raise ValueError(self.reason)
        if self.edit == "extent":
            from operands import numeric
            value = str(int(value))
            numeric("d", int(value), "Half-extent")
        elif not re.fullmatch(r"[A-Za-z][A-Za-z0-9_-]{0,47}", value):
            raise ValueError("Choose a named destination")
        raw = source[start:end]
        if raw in ("'" + self.value + "'", '"' + self.value + '"'):
            value = raw[0] + value + raw[0]
        elif raw != self.value:
            raise ValueError("Compound or escaped token · edit in Mission script")
        return source[:start] + value + source[end:]


def occurrences(source, game, objects, insert_for=None):
    """Use mission.statement for aliases and signatures. Never infer operand roles from text."""
    result, owner, offset, startup = [], "", 0, None
    for number, full in enumerate(source.splitlines(True), 1):
        base, offset = offset, offset + len(full)
        line = full.rstrip("\r\n")
        words = statement(line)
        if not words:
            continue
        matches = []
        at = 0
        while at < len(line):
            if line[at].isspace():
                at += 1
                continue
            if line[at] == "#":
                break
            m = TOKEN.match(line, at)
            if not m:
                break
            matches.append(m)
            at = m.end()
        raw = shlex.split(line, comments=True)
        aligned = len(matches) == len(raw) and all(
            shlex.split(m[0]) == [s] for m, s in zip(matches, raw))
        op = words[0]
        if op == "start":
            owner = "Startup"
            startup = (number, base + len(line), full[len(line):] or "\n")
            continue
        def add(command, slot, role, arg, value, args, edit="", reason=""):
            start = end = base
            if aligned:
                m = matches[slot]
                start, end = base+m.start(), base+m.end()
                if m[0] not in (value, '"' + value + '"', "'" + value + "'"):
                    edit, reason = "", "Escaped or compound operand · use Mission script"
            else:
                edit, reason = "", "Uncertain token boundaries · use Mission script"
            result.append(Use(number, owner, command, arg, role, value, (start, end),
                              tuple(args), edit, reason or "Inspection only · use Mission script"))
        if op in ("team", "group", "objective", "message", "when"):
            if op == "when":
                owner = words[1]
            add(op, 1, "declaration", 0, words[1], words[1:])
            if op not in ("group", "when"):
                continue
        if op == "when":
            command, args = words[2], words[3:]
            spec = TESTS[command][1]
        elif op == "group":
            command, args = op, words[2:]
            spec = "e"*len(args)
        elif op == "transfer":
            command, args, spec = op, words[1:], "ve"
        elif op in ACTIONS:
            command, args = op, words[1:]
            spec = ACTIONS[op][1]
        else:
            continue
        first = len(raw)-len(args)
        for i,(role,value) in enumerate(zip(spec,args)):
            edit = reason = ""
            if command == "navigate" and i == 1 and args[0] in objects:
                edit = "target"
            elif command == "within" and 2 <= i <= 4:
                if game == "gp2" and args[0] in objects and objects.get(args[1],{}).get("kind") == "point":
                    edit = "extent"
                else:
                    reason = "Requires verified GP2 Proximity with one object and a waypoint"
                role = "XYZ"[i-2] + " half-extent"
            elif role not in "eEtTmo":
                continue
            role = {"e":"object/group", "t":"event", "o":"objective", "m":"message"}.get(role.lower(),role)
            add(" ".join(raw[2 if op=="when" else 0:first]), first+i, role, i+1, value, args, edit, reason)
    if startup and insert_for and not any(r.command.casefold() in ("move","navigate") and r.event == "Startup"
                                         and r.args[0] == insert_for for r in result):
        number, at, newline = startup
        result.append(Use(number,"Startup","Move",2,"new destination","",(at,at),
                          (insert_for,"  ",newline),"insert"))
    return result
