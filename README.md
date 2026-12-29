# WsusOffline

A single-file tool that downloads the updates for Windows XP (French or English, 32-bit) and Windows 7 (any language, 32-bit and 64-bit), then installs them on a computer without Internet access.

The tool speaks French on a French Windows, and English on any other. You can change the language in the window; the choice is kept in `journal\wsusoff.ini`.

## Usage

1. Copy `wsusoff.exe` to a USB drive.
2. On a connected computer, run it. In **Download**, choose the system and untick the updates you do not want, then start.
3. On the computer to update, run it from the USB drive and choose **Install on this computer**. Windows 7 asks for administrator rights.
   If some updates were not downloaded, the tool asks before installing the others. A missing Service Pack stops the installation.
4. If a Service Pack fails, the tool stops: fix the cause, then run it again.
5. Accept the restarts it offers and leave the USB drive plugged in: the installation resumes when you log on.

Downloading everything takes about 5 GB. The files are stored next to the tool, in `mises-a-jour\` (updates), and the history of each computer in `journal\`.

### Command line

```
wsusoff                        open the window
wsusoff download               download everything
wsusoff download 7-x64         XP (French), XP-EN (English), 7, 7-x86 or 7-x64
wsusoff install                install on this computer
```

The French commands `telecharger` and `installer` work too.

## Good to know

- Windows XP and Windows 7 no longer receive public security fixes. Even fully updated, these computers remain vulnerable: keep them off the Internet if you can.
- Back up the computer before installing.
- Windows XP in a language other than French or English is refused. Windows XP 64-bit is not supported.
- The updates come from the Microsoft Update Catalog and are not included here. This project is not affiliated with Microsoft.

## Documentation

- [Code documentation](docs/ARCHITECTURE.md)
- [Release notes](CHANGELOG.md)

## License

[MIT](LICENSE). It covers this tool, not the Microsoft updates it downloads.
