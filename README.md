# skqe Papyrus Tools

**pex** reads, decompiles, compiles, audits and patches Skyrim's compiled Papyrus scripts (`.pex`), on
Windows, Linux and macOS, with no Creation Kit. It works on single scripts, folders, and straight out
of `.bsa` archives. Behind it is a C++17 library with no dependencies (`skqe::papyrus`). GPL-3.0-only.

**Documentation: [the wiki](https://github.com/cecell/skqe-papyrus-tools/wiki)**, with every command,
the audit rules, the ESL workflow, Linux notes, measurements and the library API.

## What it does

- **Decompile** scripts to clean Papyrus source: 14,024 of 14,026 vanilla scripts compile back identical.
- **Compile** Papyrus without the Creation Kit: identical to Bethesda's compiler on every vanilla
  script that compiler can build.
- **Audit** scripts for endless loops, piled-up threads, calls on None, dead code and unfilled
  properties (23 rules).
- **Diff** two versions of a script in plain English.
- **Renumber FormIDs** inside compiled scripts, loose or in archives, journaled and undoable: the
  script side of ESL compaction (`refs`, `patch`, `winners`).
- **Inspect** at any level: header facts, JSON, Papyrus assembly, and an assembler back.

## Download

From [Nexus Mods](https://www.nexusmods.com/skyrimspecialedition/mods/198554) or
[Releases](https://github.com/cecell/skqe-papyrus-tools/releases):

- **Windows:** `pex-<version>.zip`. Unzip and run `pex help`, or open a `.pex` with `pex.exe` to
  decompile it next to itself.
- **Linux:** `pex-<version>-linux-x64.zip`, or `pex-<version>-linux-arm64.zip` for ARM64 (aarch64).
  Unpack and run `./pex help` (glibc 2.38 or newer). GitHub also has each as a `.tar.gz`.
- **macOS** (Apple silicon, macOS 14 or newer): `pex-<version>-macos-arm64.zip`, or the `.tar.gz` on
  GitHub. The program isn't signed or notarized, so macOS stops it the first time. After unpacking,
  allow it once: `xattr -dr com.apple.quarantine pex-<version>-macos-arm64`, or System Settings >
  Privacy & Security > Open Anyway. pex doesn't find the game by itself on a Mac: give the Data folder
  and `--load-order`.

Every file is built by GitHub Actions, hashed, scanned and attested:
[Releases and Verification](https://github.com/cecell/skqe-papyrus-tools/wiki/Releases-and-Verification).

## Quick start

```text
pex decompile "Data\Scripts\MyScript.pex" --out MyScript.psc --resolve Data
pex audit "Data\MyMod.bsa" --resolve Data
pex compile MyScript.psc --flags TESV_Papyrus_Flags.flg --import "Data\Source\Scripts" --out Scripts
```

`pex help` lists every command; `pex <command> --help` shows one in full.

When scripts share a name, `decompile` and `recompile --out` write each to a file of its own and say
so. Versions before 0.99 could lose one or mix the two:
[what to run again](https://github.com/cecell/skqe-papyrus-tools/releases/tag/v0.99).

## Build

```text
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build && ctest --test-dir build
```

Windows: MSVC 14.44 (`build.cmd` sets it up). Linux: gcc 13 on Ubuntu 24.04, x86-64 or ARM64. macOS:
Apple clang on Apple silicon (releases add `-DCMAKE_OSX_DEPLOYMENT_TARGET=14.0`). Details:
[Building from Source](https://github.com/cecell/skqe-papyrus-tools/wiki/Building-from-Source).

## Releasing

Set the version in `CMakeLists.txt` and `kVersion` in `include/papyrus/pex.hpp`, add
`release_notes/<version>.md` (its first line and `## ` sections become the Nexus changelog), run the
corpus checks locally, then push a `v<version>` tag. `.github/workflows/release.yml` builds every
platform, then hashes, scans and publishes to GitHub and Nexus Mods.

## Credits

Archive reading by [bsa-reader](https://github.com/cecell/bsa-reader); load order and plugin data by
[Skyrim Query Engine](https://github.com/cecell/skyrim-query-engine). Licences of included work:
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
