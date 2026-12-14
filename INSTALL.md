# Install Framecut

Framecut is a screenshot and recording effect for KDE Plasma Wayland with OpenGL. The prebuilt downloads target x86-64 Arch Linux and compatible systems such as CachyOS. Each archive contains one native KWin plugin, a capture helper and the installer. No compiler is needed.

1. Run `kwin_wayland --version` and choose the matching **Framecut** archive from [GitHub Releases](https://github.com/Svovoniks/Framecut/releases/latest). Match all three version numbers. If no version matches, use the [source build instructions](https://github.com/Svovoniks/Framecut#build-and-test).
2. Extract the entire `.tar.gz` file. Open a terminal in the extracted folder. Run `./setup check` to check the build before installing. The standard Plasma desktop, KPipeWire, Python 3 and Qt 6 tools including qdbus6 are required. Install wl-clipboard for copying screenshots, FFmpeg with libx264 for recording and pipewire-pulse for optional audio.
3. Save your work. Run `./setup install` as your desktop user, without sudo. Sign out and back in to Plasma Wayland. The effect runs inside KWin, so a crash can end your session.
4. Press **Alt+Shift+5** to open the controls, **Alt+Shift+4** for a region or **Alt+Shift+3** for the whole desktop. Change shortcuts in **System Settings → Keyboard → Shortcuts → Framecut**. There is no launcher entry. The optional keyd commands are specific to the original development machine. Skip them on a normal installation.

To verify a download before extraction, save `SHA256SUMS` from the same release alongside the archive. Run `sha256sum --check --ignore-missing SHA256SUMS` in that directory and check that your file is listed as `OK`.

Keep the extracted folder. To update a loaded Framecut installation on the same KWin version, finish captures, close the editor and run `./setup update` from the newer archive. After an incompatible KWin upgrade, use a matching build. If the effect no longer loads, remove the old installation before installing the matching one.

To uninstall, run `./setup remove` from the extracted folder. This removes Framecut settings and leaves your saved captures intact. For recovery from a failed login see the [rollback instructions](https://github.com/Svovoniks/Framecut#rollback-and-recovery).

Framecut is distributed under GPL-2.0-or-later. The [release page](https://github.com/Svovoniks/Framecut/releases) provides the matching source code for every version.
