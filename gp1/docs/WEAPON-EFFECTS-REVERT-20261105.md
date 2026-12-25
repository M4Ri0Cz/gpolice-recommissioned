# Weapon-effects rollback — 2026-11-05

**Status, 13 December 2026:** this records the withdrawal of the first replacement attempt and is kept as written. A different implementation now exists behind **Graphics Setup → Effects**; with that row on Original the original effects described here are what the game draws. See [Remastered effects](WEAPON-EFFECTS.md).

The user cancelled the replacement-effects work and requested the previous version.
The original effects are restored. The replacement emitters, their renderer and
engine hooks, G shortcut, INI settings and test/build integration were removed.
Free-camera, time-stop and unrelated existing changes remain intact.

The executable and live INI were restored byte-for-byte from the snapshot taken
before the effects implementation:

| Restored file | SHA-256 |
| --- | --- |
| `build/gpolice-native` | `bbf3aa4f8c203ae418887aacfdd25b5b0b3bc199487af4f069188c2b1f5ba2f5` |
| `build/GPoliceNative.ini` | `b27d326d5b95f09b38119ef468cba3a73ab4812478630849a2eb71ab76193c2d` |

Verification confirmed all 37 restored-file hashes, absence of 19 task additions,
five exact source/config backups, all six baseline binary/config/asset hashes,
and all 11 normal save-file hashes. No replacement-effect source markers remain
in active code or configuration. Build metadata was regenerated successfully;
the restored executable was not rebuilt and no gameplay was launched after
cancellation. All owned private test sessions were stopped and cleaned up.

The selective reversal preserves existing HUD, camera, shadow, audio and other
work. Existing generated shadow hooks were retained when removing the effects
hooks. Cancelled code and captures remain archived under
`local/weapon-effects-20261105/`; none is part of the active build.
The earlier [effects assessment](EFFECTS-STUDY-20261105.md) remains historical
research, not a statement that replacement effects are installed.

See [rollback evidence (reference)](HISTORICAL-REFERENCES.md#ref-c4231b5908d8),
[per-file rollback hashes (reference)](HISTORICAL-REFERENCES.md#ref-8494a560e942),
and [original snapshot (reference)](HISTORICAL-REFERENCES.md#ref-c8c3a6caea17).
This verifies restoration, not new gameplay or Windows acceptance.
