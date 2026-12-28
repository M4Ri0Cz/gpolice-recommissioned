# English subtitle packs · GPSB version 1

## 26 December 2026 · Included English tracks

Both development branches include the two compiled English tracks. The game discs, speech recordings, source transcripts, review files and pack backups remain separate. The files contain timed text, speaker labels, recording identifiers and checksums. Each game uses the same file for its 32-bit and 64-bit players.

| Game | File | Bytes | Recordings | Cues |
| --- | --- | ---: | ---: | ---: |
| G-Police | [gp1.en.gps](../gp1/.local/subtitles/gp1.en.gps) | 124,322 | 682 | 1,645 |
| Weapons of Justice | [gp2.en.gps](../gp2/.local/subtitles/gp2.en.gps) | 132,065 | 723 | 1,843 |

From **Options → Game Setup** enable **English subtitles** in G-Police or **Subtitles → Show subtitles** in Weapons of Justice. Both default to off with Medium text, 75% background opacity and speaker labels enabled.

At startup [the shared presenter](subtitle_s1.cpp) reads the game’s file from `../.local/subtitles/` relative to the executable directory. Preserve those two hidden paths when copying the checkout. An absolute `GP_SUBTITLE_PACK` overrides discovery. A missing, corrupt or wrong-game file disables playback and logs a warning. An invalid override also disables playback. Clear the variable and restart to use the supplied track again. To check the two files, run the following from the repository root.

~~~sh
sha256sum gp1/.local/subtitles/gp1.en.gps gp2/.local/subtitles/gp2.en.gps
~~~

- G-Police — `1843e58a191604dc7f4de8b978847d5fa7a2cc58a75ed969ac34e04c91c34e08`
- Weapons of Justice — `326b249eaf336e658914818215c3bc38efa83fbd5c1d3d311415756dc16377ca`

The expansion also ships its [artwork](PRESENTATION.md) in `.local/ui/`. Preserve any edits before using `git restore --` with one of the two paths to recover the supplied file. The [first game](../gp1/docs/DEVELOPMENT.md) and [expansion](../gp2/docs/DEVELOPMENT.md) records describe the startup checks with `GP_SUBTITLE_TRACE=1`.

## Runtime format

Both native games read the same format. [The offline compiler](subtitle_pack.py) takes a reviewed JSON source and writes one optional pack for a single game and spoken language. [The C++17 reader](subtitle_pack.hpp) has no SDL, font or model dependency. It validates and indexes the pack once, before realtime playback. Keep transcription sources, script research and media extraction outside the public tree.

## From source to pack

The following synthetic source describes a one-second recording. Its first cue starts at 100 ms and ends at 600 ms. The source hash is an example. A real entry must use the recording’s inventory digest.

~~~json
{
  "version": 1,
  "game": "gp1",
  "locale": "en",
  "source": "example",
  "recordings": [
    {
      "key": "example",
      "kind": "radio",
      "sha256": "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
      "rate": 48000,
      "frames": 48000,
      "cues": [
        {
          "id": "example.a",
          "start": 4800,
          "end": 28800,
          "speaker": "Test",
          "text": "Ready.",
          "priority": 2
        }
      ]
    }
  ],
  "uses": [
    {
      "id": "exercise.1",
      "parts": ["example"],
      "script_sha256": null,
      "sites": []
    }
  ]
}
~~~

From the project root, save the example as `example.json` in a private scratch folder. Compile to the local filesystem before copying the finished file to any network share.

~~~sh
scratch=$(mktemp -d)
python3 -B shared/subtitle_pack.py example.json "$scratch/example.en.gps"
~~~

The CLI reads UTF-8 JSON of at most 32 MiB. It checks the whole source before opening a temporary file in the destination directory, flushes the result and replaces the destination atomically. A malformed source leaves the existing pack in place. Source and output paths must differ. Correct the indicated field and retry. The compiler discards no unknown fields silently. Reordering recordings does not change the binary.

### Authoring records

- **Game and source.** Version 1 accepts `gp1` or `gp2` and English `en`. The source ID identifies the original edition. An ID uses 1–96 ASCII letters, digits or characters from `_.:-`. A digest uses 64 lowercase hexadecimal digits and cannot be all zero. No bytes of the recording are embedded.
- **Recordings.** One key identifies a stock WAV, XA bank and channel, narration slot or film, using the exact spelling supplied by the game's audio adapter. Keys contain 1–31 ASCII letters, digits, hyphens or underscores. Kinds are `radio`, `narration` and `film`. Rate is 8,000–192,000 source frames per second. A stereo frame covers both channels. The duration must fit fewer than 2²⁴ milliseconds after rounding up. Keep the original timing origin, including silence and decoder priming.
- **Uses.** Each unique usage ID retains the ordered keys of all 1–16 parts. A prefix and a body have independent timelines. Multiple usages can point to the same recording. A script digest may be null where no script hash exists. Each optional event site is a triple of non-negative 32-bit event index, action index and opcode. The compiler accepts up to 32,768 uses with at most 4,096 sites each. Every recording must be referenced and every part must resolve. Never add a fictitious voice to cover a text-only event.
- **Cues.** Each stable ID is unique within a source. Preserve it when editing or retiming. Start is inclusive and end exclusive in source frames. Adjacent intervals may touch. A cue must occupy at least one displayed clock tick. Priority is 0–3, with larger values taking precedence. The migration uses 2 for radio and 1 for narration and films. Speaker and phrase allow 1–31 and 1–127 printable ASCII characters respectively, matching the English atlas. A single `|` inside a phrase marks an approved line break. The compiler rejects empty lines, outer spaces, padding around breaks, controls and unsupported glyphs.
- **Scope.** Uses, cue IDs, kinds and source ID stay in the editable JSON for cross-reference. The player resolves recordings using the existing playback adapters and the pack's game and locale. Version 1 stores inventory hashes for provenance. It does not read back all installed audio or retime replacement recordings. Select the pack compiled for the installed stock media. An alternative recording with a different timebase needs an independently checked mapping before use.

## Binary layout

All integers are unsigned little-endian. Strings are a single-byte length followed by that many printable bytes, with no terminator or alignment padding. The 4 MiB maximum includes the header and trailer.

| Sequence | Data in file order |
| --- | --- |
| Header, 16 bytes | Four bytes `GPSB`, version byte 1, game byte 1 or 2, two bytes `en`, 32-bit total file size and 32-bit recording count |
| Recording, 1–2,048 per pack | Length-prefixed key, 32-bit rate, 32-bit frame count, 16-bit cue count, 32 raw bytes of source SHA-256, then this recording’s cues |
| Cue, 1–2,048 per recording, up to 32,768 per pack | 32-bit start frame, 32-bit end frame, priority byte, length-prefixed speaker and phrase |
| Trailer, 4 bytes | CRC-32 of all preceding bytes using the same convention as Python `zlib.crc32`. This detects accidental corruption. It does not authenticate the publisher. |

The reader accepts an absolute regular-file path and an expected game. It checks byte count, checksum, game, language, version, sorted unique keys, frame bounds, cue ordering, text limits and exact end of payload. It converts each frame boundary with `ceil(frame × 1000 / rate)` using 64-bit arithmetic. A source cursor truncated to whole milliseconds cannot trigger a cue before the declared start frame. The old private millisecond inputs convert to `floor(ms × rate / 1000)` frames for the one-time migration, which round-trips every original millisecond at the supported rates.

Call `gp_sub::load(path, game, pack)` into an empty pack before publishing it to playback. On failure it returns false and leaves its output untouched. The caller can disable the optional layer and log a diagnostic. No fallback to a different game or language occurs here. A successful pack is sorted by bytewise key, with one time-ordered cue vector per key. The reader performs no file I/O during playback.

## Reproduce the checks

Run [the test script](test_subtitle_pack.py) from the project root. It builds a disposable reader probe under a private home, checks free space before compilation and removes the temporary files on exit. With a multilib C++ toolchain, repeat with `--m32`. If HOME points to a small temporary filesystem, use `--space-root` to name the actual project storage volume for the disk check.

~~~sh
python3 -B shared/test_subtitle_pack.py
python3 -B shared/test_subtitle_pack.py --m32
~~~

If you have the private compiler inputs, add `--packs DIR` for the directory containing each game's matching `.en.json` and `.en.gps` pair. Add `--s1 DIR` to compare every original key, interval, speaker and phrase from `gp1.tsv` and `gp2.tsv` against the loaded records. The probes also test unsupported games and locales, malformed counts, bad lengths and digests, unordered keys, invalid intervals, bad text, damaged checksums, truncation, extra data and non-regular files. Some malformed cases have a recomputed checksum so structural checks run independently. These are format and clock conversion tests. Game presentation, queue delivery and audio synchronisation require their own playback tests.
