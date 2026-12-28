"""Exercise the actual wide-argv player with private config and campaign-save fixtures."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


def main():
    player, save_writer, template, work = map(Path, sys.argv[1:])
    system = Path(os.environ["SystemRoot"]) / "System32"
    with tempfile.TemporaryDirectory(prefix="s2-", dir=work) as temporary:
        root = Path(temporary)
        profile = root / "příliš žluťoučký"
        profile.mkdir()
        app = profile / "aplikace"
        app.mkdir()
        for dll in player.parent.glob("*.dll"):
            shutil.copyfile(dll, app / dll.name)
        staged_player = app / player.name
        shutil.copyfile(player, staged_player)
        config = profile / "nastavení-音.ini"
        save = profile / "uložení-音.wojsave"
        shutil.copyfile(template, config)
        env = dict(os.environ, PATH=str(system), LOCALAPPDATA=str(profile),
                   XDG_CONFIG_HOME=str(profile), XDG_DATA_HOME=str(profile),
                   TEMP=str(root), TMP=str(root), SDL_AUDIODRIVER="dummy", SDL_VIDEODRIVER="dummy")
        env.pop("WOJ_CONFIG", None)
        env.pop("GP_SUBTITLE_PACK", None)
        env.pop("GP_SUBTITLE_S1", None)

        def run(exe, expected, *args):
            command = [str(exe), *map(str, args)]
            result = subprocess.run(command, cwd=root, env=env, capture_output=True,
                                    text=True, encoding="utf-8", timeout=15)
            print(f"{command!r} exit={result.returncode}\n{result.stdout}{result.stderr}", end="")
            if result.returncode != expected:
                raise RuntimeError(f"Expected exit {expected}, got {result.returncode}")
            return result.stdout

        before = config.read_bytes()
        assert str(config).replace("\\", "/") in run(staged_player, 0, "--check-config", config).replace("\\", "/")
        env["WOJ_CONFIG"] = str(config)
        assert "controls:" in run(staged_player, 0, "--check-config")
        assert "built-in defaults" in run(staged_player, 0, "--no-config", "--check-config")
        run(staged_player, 2, "--check-config", profile / "chybějící.ini")
        assert config.read_bytes() == before
        run(staged_player, 0, "--config", config, "--windowed", "--resolution", "1024x768", "--set-display")
        assert b"1024" in config.read_bytes()
        run(staged_player, 0, "--check-config", config)
        run(save_writer, 0, "fixture.wojsave")
        (root / "fixture.wojsave").rename(save)
        before = save.read_bytes()
        assert run(staged_player, 0, "--inspect-save", save).strip() == "story 2"
        bad_save = profile / "poškozený.wojsave"
        bad_save.write_bytes(before[:-1])
        run(staged_player, 1, "--inspect-save", bad_save)
        assert save.read_bytes() == before


if __name__ == "__main__":
    main()
