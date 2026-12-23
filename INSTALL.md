# Install Framecut

Framecut runs inside KWin on KDE Plasma Wayland with OpenGL. The downloads include a native plugin, a capture helper and the installer for x86-64. Save your work before activating the effect because a compositor crash can end your session.

Run `kwin_wayland --version` and choose the file for your distribution from [GitHub Releases](https://github.com/Svovoniks/Framecut/releases/latest). Match **all three KWin version numbers**. If no version matches, use the [source build instructions](https://github.com/Svovoniks/Framecut#build-and-test).

To verify the download, save `SHA256SUMS` from the same release alongside the file. Run `sha256sum --check --ignore-missing SHA256SUMS` in that directory and check that your file is listed as `OK`.

## Debian, Kubuntu and Fedora KDE

In the download directory, install the package for your system. Use the exact filename if you have several versions.

- On Debian 13 (Trixie), run `sudo apt install ./framecut-*-debian13-*.deb`.
- On Kubuntu 26.04, run `sudo apt install ./framecut-*-ubuntu26.04-*.deb`.
- On Kubuntu 26.10, run `sudo apt install ./framecut-*-ubuntu26.10-*.deb`.
- On Fedora, run `sudo dnf install ./framecut-*.rpm`.

Each DEB uses its distribution's KWin, Qt and KDE libraries. Choose the build for your exact distribution release, even if another DEB has the same KWin version. If you use backports, check that your installed KWin still matches the filename.

The package installs the `framecut` command and a copy of the binaries under `/usr/lib/framecut`. Each desktop user enables the effect separately. **Run these commands without sudo.**

```sh
framecut check
framecut install
```

Sign out and back in. To update an existing, loaded installation on the same KWin version, install the newer package, finish captures, close the editor and run `framecut update`. The package manager leaves per-user copies and settings alone.

To uninstall, run `framecut remove` in each account that enabled it. Then run `sudo apt remove framecut` or `sudo dnf remove framecut`. If a KWin upgrade conflicts with the package, remove Framecut first and install a matching build after upgrading.

## Arch Linux and compatible systems

Extract the entire Framecut `.tar.gz` archive. Open a terminal in the extracted folder. Run `./setup check` and then `./setup install` as your desktop user, without sudo. Sign out and back in. Keep the folder for `./setup remove`. To update a loaded installation on the same KWin version, finish captures, close the editor and run `./setup update` from the newer archive.

The archive needs the Plasma desktop, KPipeWire, Python 3 and Qt 6 tools including qdbus6. Install wl-clipboard for copying screenshots, FFmpeg for recording and pipewire-pulse for optional audio.

## Using Framecut

Press **Alt+Shift+5** to open the controls, **Alt+Shift+4** for a region or **Alt+Shift+3** for the whole desktop. Change shortcuts in **System Settings → Keyboard → Shortcuts → Framecut**. There is no launcher entry. The optional keyd commands are specific to the original development machine. Skip them on a normal installation.

The default shortcuts follow the physical number row across keyboard layouts. KDE lists them as `Alt+%`, `Alt+$` and `Alt+#` respectively. If another action already uses the symbol produced by your layout, it keeps that shortcut.

To copy screenshots without saving files, choose a screenshot mode and select **Options → Save to → Clipboard Only**. This also applies to quick captures. Choose a folder again to save screenshots. If copying fails in clipboard-only mode, Framecut shows an error and leaves no file.

Click the floating screenshot thumbnail to annotate it. In **Clipboard Only** mode, click **Copy** or press **Ctrl+C** or **Ctrl+S** to put your edits on the clipboard without saving a file. If the thumbnail is hidden, turn on **Options → Show Floating Thumbnail** before the next capture.

To highlight mouse presses, choose a recording mode and enable **Options → Capture → Show Mouse Clicks**. Recordings use H.264 when FFmpeg has libx264 and MPEG-4 Part 2 otherwise, including on stock Fedora 45. Both save as MP4.

On Debian 13 with KWin 6.3, the timer hides when it cannot fit outside the recorded area. Use **Alt+Shift+5** or **Escape** to stop and save. Window recording captures the client area. Screen recordings may include a software cursor.

Removing the effect clears Framecut settings and leaves your saved captures intact. For recovery from a failed login see the [rollback instructions](https://github.com/Svovoniks/Framecut#rollback-and-recovery).

Framecut is distributed under GPL-2.0-or-later. The [release page](https://github.com/Svovoniks/Framecut/releases) provides the matching source code for every version.
