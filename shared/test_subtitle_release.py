#!/usr/bin/env python3
"""Run without game data, installed players or an existing profile."""
import hashlib
import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import subtitle_release as release
from test_subtitle_pack import source


def digest(data):
    return hashlib.sha256(data).hexdigest()


class Install(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name).resolve()
        self.package = self.root / "en"
        self.source = self.root / "source"
        self.source.write_text(json.dumps(source()))
        self.payload = release.compile_pack(source())
        pins = dict(sha256=digest(self.payload), base_sha256=digest(b"previous"),
                    players={f"gp1/{b}/player": digest(b.encode()) for b in ("build", "build32")})
        change = patch.dict(release.QUALIFIED, {"gp1": pins})
        change.start()
        self.addCleanup(change.stop)
        self.player("build")
        self.target = self.root / "gp1/.local/subtitles/gp1.en.gps"
        self.saved = self.target.with_suffix(".gps.pre-s6")
        self.build()

    def player(self, name):
        path = self.root / "gp1" / name / "player"
        path.parent.mkdir(parents=True)
        path.write_bytes(name.encode())
        path.chmod(0o700)
        return path

    def build(self):
        return release.build("gp1", self.source, self.package)

    def apply(self, action="install"):
        return release.apply(action, "gp1", self.root, self.package)

    def test_standalone_and_absence(self):
        self.assertEqual(self.build(), "already built")
        self.assertEqual(self.apply(), "installed")
        self.assertEqual(self.apply(), "already installed")
        self.assertEqual(self.apply("verify"), "verified")
        self.apply("rollback")
        self.assertFalse(self.target.exists())
        self.assertFalse((self.root / "gp2").exists())
        self.apply()
        self.assertEqual(self.target.read_bytes(), self.payload)

    def test_upgrade(self):
        self.player("build32")
        self.target.parent.mkdir(parents=True)
        self.target.write_bytes(b"previous")
        settings = self.root / "gp1/game.ini"
        settings.write_bytes(b"user")
        self.apply()
        self.apply()
        self.apply("rollback")
        self.assertEqual(self.target.read_bytes(), b"previous")
        self.assertEqual(settings.read_bytes(), b"user")

    def test_full_line_players_and_original_manifest(self):
        pin = {f"gp1/{b}/player": digest(b"full " + b.encode()) for b in ("build", "build32")}
        with patch.dict(release.FULL_LINE_PLAYERS, {"gp1": pin}):
            self.apply()
            player = self.root / "gp1/build/player"
            player.write_bytes(b"full build")
            self.apply("verify")
            compat = self.player("build32")
            with self.assertRaises(ValueError):
                self.apply("verify")
            compat.write_bytes(b"full build32")
            self.apply("verify")
            self.apply()
            self.apply("rollback")
            self.assertFalse(self.target.exists())

    def test_mixed_players(self):
        self.player("build32").write_bytes(b"old")
        with self.assertRaises(ValueError):
            self.apply()
        self.assertFalse(self.target.parent.exists())

    def test_unqualified_input(self):
        with self.assertRaises(ValueError):
            release.read_package("gp2", self.package)
        (self.package / self.target.name).write_bytes(self.payload[:-1])
        with self.assertRaises(ValueError):
            self.apply()
        self.assertFalse(self.target.parent.exists())

    def test_preserve_edits(self):
        self.apply()
        self.target.write_bytes(b"changed")
        for action in ("install", "rollback", "verify"):
            with self.assertRaises(ValueError):
                self.apply(action)
        self.assertEqual(self.target.read_bytes(), b"changed")

    def test_truncated_backup(self):
        self.apply()
        self.saved.write_bytes(b"")
        with self.assertRaises(ValueError):
            self.apply("rollback")
        self.assertEqual(self.target.read_bytes(), self.payload)

    def test_redirect(self):
        (self.root / "gp1/.local").symlink_to(self.package)
        with self.assertRaises(ValueError):
            self.apply()

    def test_interrupted_upgrade(self):
        self.target.parent.mkdir(parents=True)
        self.target.write_bytes(b"previous")
        replace = os.replace

        def interrupt(src, dst):
            if dst == self.target:
                raise OSError("simulated disk full")
            replace(src, dst)

        with patch("os.replace", interrupt), self.assertRaises(OSError):
            self.apply()
        self.assertEqual(self.target.read_bytes(), b"previous")
        self.assertEqual(set(self.target.parent.iterdir()), {self.target, self.saved})
        self.apply()
        self.apply("rollback")
        self.assertEqual(self.target.read_bytes(), b"previous")


if __name__ == "__main__":
    unittest.main()
