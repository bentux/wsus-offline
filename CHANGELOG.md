# Release notes

## 1.2.0 (2026-12-29)

- New window, opened when the tool is run without arguments. It replaces the text menu; the commands `download` and `install` still work.
- The updates to download can be chosen one by one.
- The display language can be chosen: French or English.
- When some updates were not downloaded, the tool asks whether to install the others instead of refusing. A missing Service Pack still stops the installation.

## 1.1.0 (not published, included in 1.2.0)

- English Windows XP (32-bit) is supported: 167 files, in their own folder `mises-a-jour\XP-EN-x86`. French downloads stay where they are.
- The tool speaks English when Windows is not in French.
- New commands `download` and `install`. `telecharger` and `installer` still work.
- The descriptions of the Windows 7 updates are now in English for everyone.
- The documentation is now in English.

## 1.0.1 (2026-12-28)

- Fix: an update refused as "not applicable" is no longer recorded as done. Version 1.0.0 could report "already up to date" when some updates were missing.
- The history of each computer starts from zero: updates already installed may be run again once.
- The installation stops if a Service Pack fails.
- An unknown system name on the command line shows the possible values.
- The build and `buildxp.py` work from the repository, without copying files by hand.

## 1.0.0 (2026-12-19)

First version of WsusOffline, to update Windows XP and Windows 7 computers without Internet access.

### Features

- Downloads from Microsoft servers, with a SHA-1 check.
- 189 files in the list: 167 for French Windows XP 32-bit, 11 for Windows 7 32-bit and 11 for Windows 7 64-bit.
- Silent installation in the right order, resuming after each restart.
- Separate log and history for each computer.

### Good to know

- The updates are not included: allow about 4 GB for everything.
- The installation needs administrator rights. Back up the computer before you start.
- The executable is not signed: Windows or an antivirus may show a warning.
- Windows XP and Windows 7 no longer receive public fixes: keep these computers off the Internet if you can.
