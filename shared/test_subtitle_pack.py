#!/usr/bin/env python3
"""Exercise the S2 compiler against the same C++ header used by both games."""
import argparse
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import zlib

from subtitle_pack import compile_file, compile_pack

# The sentinel also checks that a parse failure leaves the old pack intact.
PROBE = r"""
#include "subtitle_pack.hpp"
#include <cstdio>
#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
    if (argc != 3) return 2;
    const auto game = std::filesystem::path(argv[1]).u8string();
    const auto path = std::filesystem::path(argv[2]).u8string();
#else
int main(int argc, char** argv) {
#endif
    if (argc != 3) return 2;
    gp_sub::Pack p(1);
    p.front().key[0] = 'X';
#ifdef _WIN32
    const bool loaded = gp_sub::load(path.c_str(), game.c_str(), p);
#else
    const bool loaded = gp_sub::load(argv[2], argv[1], p);
#endif
    if (!loaded)
        return p.size() == 1 && p.front().key[0] == 'X' ? 1 : 3;
    for (const auto& t : p) {
        for (const auto& c : t.cues)
            std::printf("%s\t%u\t%u\t%s\t%s\t%u\n", t.key, c.begin, c.end, c.speaker, c.words, c.priority);
    }
    return 0;
}
"""


def source():
    recordings = []
    for key in ("B", "A"):
        entries = [dict(id=key+str(i), start=a, end=b, priority=i, speaker="Voice", text="Test|cue")
                   for i, (a,b) in enumerate(((1, 4800), (4800, 48000)))]
        recordings.append(dict(key=key, rate=48000, frames=48000, sha256="ef"*32,
                               kind="radio", cues=entries))
    uses = [dict(id="a", parts=["A","B"], script_sha256=None, sites=[[1,2,9]])]
    return dict(version=1, source="test", game="gp1", locale="en", recordings=recordings, uses=uses)


def check_source(folder):
    first = compile_pack(source())
    same = source()
    same["recordings"].reverse()
    assert first == compile_pack(same)
    bad = []
    for key, value in (("game","gp3"), ("locale","fr"), ("version",True), ("uses",[]),
                       ("unrecognised",0), ("version",2), ("recordings",[])):
        doc = source()
        doc[key] = value
        bad.append(doc)
    for key, value in (("rate",0), ("rate",192001), ("frames",2**32), ("frames",2**31),
                       ("key","A"), ("key","bad key"), ("kind","silent"), ("sha256","0"*64),
                       ("sha256","A"), ("cues",[])):
        doc = source()
        doc["recordings"][0][key] = value
        bad.append(doc)
    for key, value in (("id","A0"), ("priority",4), ("start",1), ("start",47999),
                       ("end",48001), ("end",4800), ("end",4800.5), ("speaker",""), ("speaker","A|B"),
                       ("speaker","x"*32), ("text","\n"), ("text","\u00a3"), ("text","x"*128),
                       ("text"," |A"), ("text","x|"), ("text","a|b|c"), ("text","a |b")):
        doc = source()
        doc["recordings"][0]["cues"][1][key] = value
        bad.append(doc)
    for key, value in (("parts",["A"]), ("parts",["A","Z"]), ("sites",[[0,1]])):
        doc = source()
        doc["uses"][0][key] = value
        bad.append(doc)
    for doc in bad:
        try:
            compile_pack(doc)
        except ValueError:
            continue
        raise AssertionError("accepted invalid source")
    # A single frame can represent no integer millisecond. Also check duplicate JSON keys.
    doc = source()
    doc["recordings"][0]["cues"][0]["end"] = 2
    src, target = folder/"bad.json", folder/"old.gps"
    target.write_bytes(first)
    for broken in ('{"version":2,'+json.dumps(source())[1:], json.dumps(doc)):
        src.write_text(broken)
        try:
            compile_file(src,target)
        except ValueError:
            assert target.read_bytes() == first
        else:
            raise AssertionError("overwrote old pack")
    print(len(bad)+2, "invalid source checks, deterministic bytes and preserved prior output")
    return first


def run(folder, args):
    probe = folder/("read.exe" if os.name == "nt" else "read")
    files = folder/"reader.cpp"
    files.write_text(PROBE)
    flags = ["-m32"] if args.m32 else []
    if os.name == "nt":
        flags += ["-municode", "-static"]
    env = dict(os.environ, HOME=str(folder), XDG_CONFIG_HOME=str(folder/"config"))
    free = shutil.disk_usage(args.space_root).free
    if free < 25000000000:
        raise RuntimeError("less than 25 GB free before compiling reader probe")
    print("Available bytes before probe", free)
    subprocess.run([args.cxx, "-std=c++17", "-Wall", "-Wextra", "-pedantic", "-Werror",
                    *flags, "-I", Path(__file__).resolve().parent, files, "-o", probe],
                   cwd=folder, env=env, timeout=90, check=True)
    def invoke(path, game="gp1", expected=1):
        result = subprocess.run([probe,game,path], env=env, cwd=folder, capture_output=True, timeout=5)
        assert result.returncode == expected, (path,game,result.returncode)
        return result.stdout.replace(b"\r\n", b"\n")

    valid = check_source(folder)
    path = folder/"test.gps"
    invalid_paths = [path, folder]
    if os.name == "nt":
        path = folder/"příliš žluťoučký"/"řeč.gps"
        path.parent.mkdir()
        invalid_paths.append(path)
    else:
        fifo = folder/"pipe"
        os.mkfifo(fifo)
        invalid_paths.append(fifo)
    for invalid in invalid_paths:
        invoke(invalid)
    path.write_bytes(valid)
    invoke(path.name)
    invoke(path, "gp2")
    invoke(path, "bad")
    assert invoke(path, expected=0) == b"".join(
        key+b"\t1\t100\tVoice\tTest|cue\t0\n"+key+b"\t100\t1000\tVoice\tTest|cue\t1\n"
        for key in (b"A", b"B"))
    def seal(body):
        return body + struct.pack("<I",zlib.crc32(body))

    # Valid CRC for malformed structures, so fields are exercised independently.
    changed = [(0,b"BAD!"), (4,b"\2"), (5,b"\2"), (6,b"de"), (8,b"\0"*4),
               (12,b"\0"*4), (12,b"\1\10\0\0"), (16,b"\0"), (17,b"/"),
               (18,b"\0"*4), (22,b"\xff"*4), (26,b"\0\0"), (26,b"\1\10"),
               (28,b"\0"*32), (60,b"\xff"*4), (64,b"\2\0\0\0"),
               (68,b"\4"), (69,b"\x20"), (70,b"\0"), (70,b"|"),
               (75,b"\x80"), (76,b"|"), (76,b"\xfe"), (76,b" "),
               (84,b"\0"*4), (109,b"A")]
    invalid = [b"",valid[:19],valid+b"A",valid[:-1],valid[:-1]+bytes([valid[-1]^1])]
    for i, data in changed:
        body = bytearray(valid[:-4])
        body[i:i+len(data)] = data
        invalid.append(seal(body))
    for body in (bytearray(valid[:-5]), bytearray(valid[:-4]+b"x")):
        struct.pack_into("<I", body,8,len(body)+4)
        invalid.append(seal(body))
    for i, data in enumerate(invalid):
        path.write_bytes(data)
        try:
            invoke(path)
        except AssertionError as exc:
            raise AssertionError(f"malformed pack #{i}") from exc
    with path.open("wb") as f:
        f.truncate((4<<20)+1)
    invoke(path)
    print(len(invalid)+7, "bad file, path, game and pack checks")
    if args.packs:
        for game in ("gp1","gp2"):
            base = args.packs/game
            pack = base.with_suffix(".en.gps")
            assert compile_pack(json.loads(base.with_suffix(".en.json").read_text())) == pack.read_bytes()
            output = invoke(pack.resolve(),game,0).decode("ascii").splitlines()
            if args.s1:
                lines = [x.rsplit("\t",1)[0] for x in output]
                assert sorted(lines) == sorted((args.s1/(game+".tsv")).read_text().splitlines())
            print(game,len(output),"cues passed")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--packs", type=Path)
    cli.add_argument("--s1", type=Path)
    cli.add_argument("--space-root", type=Path, default=Path.home())
    cli.add_argument("--cxx", default="c++")
    cli.add_argument("--m32", action="store_true")
    args = cli.parse_args()
    if not __debug__ or (args.s1 and not args.packs):
        cli.error("enable assertions and supply --packs with --s1")
    with tempfile.TemporaryDirectory() as folder:
        run(Path(folder).resolve(), args)
