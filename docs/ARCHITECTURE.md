# WsusOffline code documentation

The project has two parts: Python scripts that prepare the list of updates, and a C program that downloads and installs them. The list is built into the executable at compile time.

```
Microsoft Update Catalog
   │  cat.py
   ├── build7.py  → win7.csv ┐
   └── buildxp.py → xp.csv   ┴→ manifest.csv → gen_manifest.py → manifest.h → wsusoff.exe
```

## Files

| File | Role |
|---|---|
| `cat.py` | Searches the Microsoft catalog and gets the addresses and hashes |
| `build7.py` | Produces the Windows 7 list, from 11 chosen updates |
| `buildxp.py` | Produces the French and English Windows XP lists, from `data/xp_detail.json` |
| `manifest.csv` | Full list: `win7.csv` followed by `xp.csv` |
| `src/gen_manifest.py` | Turns `manifest.csv` into a C string |
| `src/core.c`, `core.h` | Rules without any Windows call, so they can be tested anywhere |
| `src/main.c` | Command line, download, verification, installation, restart |
| `src/gui.c` | The window: Win32 controls with their own drawing, so that it runs and looks the same from Windows XP to 7 |
| `src/app.h` | What `main.c` and `gui.c` share |
| `src/wsusoff.rc`, `.ico`, `.manifest` | Icon and version of the Windows controls |
| `src/test_core.c` | Tests of `core.c` |

## Manifest format

One line per file, 7 fields separated by `;`. Lines starting with `#` are ignored.

```
os;arch;order;kb;url;sha1;description
```

- `os` is `XP` (French), `XP-EN` (English) or `7`, and `arch` is `x86` or `x64`. Windows XP updates only install on a system in their own language; Windows 7 updates work with every language.
- `order` sets the installation order, starting with the Service Packs.
- `sha1` holds 40 hexadecimal characters. An invalid line is ignored.

The list has 356 entries: 167 for French XP, 167 for English XP, 11 for Windows 7 32-bit and 11 for Windows 7 64-bit. The program accepts 512 at most (`items` in `main.c`).

## Messages

Each message is written in both languages with `L("French", "English")`. The language chosen in the window (`journal\wsusoff.ini`) decides which one is shown, on the command line too. Without a choice, it is French on a French Windows and English on any other. The folder names `mises-a-jour` and `journal` are the same in both, so that existing USB drives keep working.

## Window

Without arguments, the tool detaches from its console and opens the window. The work runs in one worker thread, which calls the same `download` and `install` functions as the command line. The worker reports through the `gui_*` functions, which send messages to the window's thread. The Stop button sets `stop`: a download stops at once, an installation stops after the current update.

The hidden arguments `gui-install` (open the window and start installing) and `partial` (the user agreed to install without the missing updates) are used by the tool to restart itself, as administrator or after a reboot.

## Download

1. A file already present with the right hash is not downloaded again.
2. The download goes to a `.part` file, renamed only if the SHA-1 hash is right.
3. If HTTPS fails, the tool tries again over HTTP, because Windows XP cannot do modern HTTPS. The hash check then protects the content.

## Installation

1. The tool checks the Windows version, the installed language for XP, and the administrator rights.
2. It verifies every file it needs **before** starting. If one is altered, or a Service Pack is missing, nothing is installed. If other files are missing, because they were not selected for download, it asks before going on.
3. Each file is verified again and locked right before it runs, so that it cannot be replaced in between.
4. `.msu` files go through `wusa.exe`, and the other files are run directly in silent mode.
5. If an update requires it, the tool registers itself in the `RunOnce` registry key, then offers to restart.

| Installer code | Result |
|---|---|
| `0` | Installed |
| `3010`, `1641` | Installed, restart required |
| `0x240006` | Already installed |
| `0x80240017` | Not applicable for now: offered again on the next run |
| Other | Failure, written to the log; the installation goes on, except after a Service Pack |

`needs_reboot_now` lists the updates that need a restart before going on: Service Packs, some servicing stacks, SHA-2 support, the 2016 rollup and .NET 4.8.

### History of each computer

- `journal\<computer>.log`: messages with their time.
- `journal\<computer>.fait` ("done"): files installed or already present, not run again. Delete it to replay everything. The `.ok` files of version 1.0.0 are ignored, because they could list updates that were not installed.

## Build

You need `gcc`, `python3` and `i686-w64-mingw32-gcc`, for example on Linux or WSL.

```sh
sh src/build.sh
```

The script runs the tests, then creates `src/wsusoff.exe`.

## Update the list

From the root of the project, with Internet access:

```sh
python3 build7.py > win7.csv
python3 buildxp.py > xp.csv
cat win7.csv xp.csv > manifest.csv
```

The script that produced `data/xp_detail.json` is not in the repository.

Review the differences before building: the hashes in the manifest decide what the tool will agree to run.

## Known limits

- SHA-1 is the hash the catalog provides. It detects a corrupted or altered file, but it is weaker than SHA-256.
- If the USB drive changes letter after a restart, the installation does not resume by itself: run the tool again by hand.
- The tests cover `core.c`, not the download or the real installation.
