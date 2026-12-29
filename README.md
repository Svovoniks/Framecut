<img src="assets/org.framecut.Capture.svg" width="72" height="72" alt="Framecut logo">

# Framecut

A screenshot and screen recorder for KDE Plasma 6 on Wayland. The selector, toolbar, preview and recording timer are painted inside KWin, including in Overview. An ordinary Qt window opens only for explicit editing.

[See the selector and Options menu](assets/options-menu.png) · [Watch the original Overview demo](evidence/overview-demo.mp4) · [Test results and limits](TESTING.md)

## Download and install

**[Download Framecut from GitHub Releases](https://github.com/Svovoniks/Framecut/releases/latest)** · [Requirements and installation](INSTALL.md)

Run `kwin_wayland --version` before downloading. Choose the file for your distribution and **exact KWin version**, including the patch number. The builds target x86-64 Plasma Wayland with OpenGL.

| System | Download | Install from the download directory |
| --- | --- | --- |
| Debian 13 (Trixie) | `.deb` | `sudo apt install ./framecut-*-debian13-*.deb` |
| Kubuntu 26.04 | `.deb` | `sudo apt install ./framecut-*-ubuntu26.04-*.deb` |
| Kubuntu 26.10 | `.deb` | `sudo apt install ./framecut-*-ubuntu26.10-*.deb` |
| Fedora 45 KDE | `.rpm` | `sudo dnf install ./framecut-*.rpm` |
| Arch Linux and compatible systems such as CachyOS | `.tar.gz` | Extract the matching Framecut archive and open a terminal in its folder. |

Run **`framecut check`** and **`framecut install`** as your desktop user. For the archive, use `./setup check` and `./setup install`. Save your work, sign out and back in, then press **Alt+Shift+5**. To update a loaded installation on the same KWin version, use `framecut update` or `./setup update`.

The effect runs inside the compositor. If your version is missing, [build locally](#build-and-test) and test in an isolated session before installation. After upgrading KWin, check for a matching build.

## Changing the shortcuts

1. Open **System Settings → Keyboard → Shortcuts**. Search for **Framecut** and select it under **Applications**. The command `systemsettings kcm_keys` opens the same page.
2. Expand the action you want. Uncheck any default you want to replace. Under **Custom shortcuts**, click **Add…** and press the new keys.
3. Click **Apply**. To disable an action completely, uncheck both defaults and remove its custom keys. To restore it, check the desired defaults again and apply.

The three defaults follow the physical **3, 4 and 5 keys on the number row** when you switch keyboard layouts. KDE lists them using the shifted US symbols. For example, leave `Alt+$` checked to use Alt+Shift+4 in both English and Russian. Unchecking it turns off that physical shortcut across layouts. The function-key alternatives and any custom shortcuts remain independent.

| Action in [KDE Shortcuts](evidence/shortcuts.png) | Physical keys | Shown in KDE | Alternative |
| --- | --- | --- | --- |
| Capture Entire Desktop | Alt+Shift+3 | `Alt+#` | Meta+Shift+F9 |
| Capture Region or Window | Alt+Shift+4 | `Alt+$` | Meta+Shift+F10 |
| Show Controls or Stop Recording | Alt+Shift+5 | `Alt+%` | Meta+Shift+F11 |

If another action already owns a default, Framecut leaves it unchecked on first registration. An existing KDE shortcut for the symbol produced by the active layout also takes priority. For example, if you assigned `Alt+;` to another action, that action keeps Alt+Shift+4 on the standard Russian layout. Keyboard remappers can change the keys before they reach KDE.

## Using Framecut

| Keys after installation | Action |
| --- | --- |
| Alt+Shift+3 or Meta+Shift+F9 | Capture the whole workspace across displays. |
| Alt+Shift+4 or Meta+Shift+F10 | Drag in either direction and release to capture an area. Tap Space before dragging to select a window, then click its live thumbnail or desktop window. Space switches back. |
| Alt+Shift+5 or Meta+Shift+F11 | Open the floating controls in your last capture mode. During recording, press again to stop. |
| Escape | Close a menu, cancel selection or cancel a countdown. During recording, stop and save. |
| Tab, Shift+Tab and Enter | Select the next or previous mode and confirm. |
| Space in the floating controls | Switch between window and area selection for the current capture type. |
| A in a recording mode | Open audio choices. Use arrows and Enter to choose. Escape closes the list. |
| O in the floating controls | Open Options. Use arrows and Space or Enter to toggle a setting. Escape closes the menu. |
| Right click | Cancel selection or dismiss a preview. |

**Alt+Shift+4 freezes the desktop when the selector opens.** Drag over the image to capture that moment, even if a video continues playing or a menu disappears underneath. Immediate area and display screenshots in the floating controls use the same frozen frame. Escape or right-click returns to the live desktop.

Window selection stays live so KWin can capture the whole window, including covered parts. Recording modes and timed shots also stay live. Switching back to an immediate area or display screenshot freezes a fresh frame.

Choose a screen, window or area for either a screenshot or a recording. By default, the palette remembers the last of these six modes, even if you press Escape or sign out. The quick shortcuts leave this choice alone. Hover over the buttons for names. Click a display or window directly to capture it. Drag inside an area to move it, drag any edge or corner to resize it, or draw outside to replace it. The area survives mode changes. The readout shows logical pixels while you drag. The palette steps aside while dragging and chooses the opposite edge of the display if it would cover the pointer. The controls stay put as you move toward them.

Release the mouse after drawing, moving or resizing the area to remember it. You can then press Escape without taking a screenshot. Escape during a drag discards the unfinished change. Quick Alt+Shift+4 captures, windows and full displays leave the menu’s area alone.

Framecut stores the rectangle in logical pixels relative to the display containing the largest part of it. If that display disappears or shrinks, the menu fits the selection on an available display. Opening the menu alone preserves the original coordinates. To choose another area, drag from outside the current selection.

### Record a window

Press **Alt+Shift+5** and choose **Record a window**, the middle of the three recording buttons. Move the pointer over a window to highlight it, then click the window or press Enter. You can also click a window thumbnail in KDE Overview.

Framecut follows that window as it moves. Other windows can cover it without appearing in the video. If you resize the window, Framecut fits it into the original video dimensions and adds black margins when the shape changes. Close the window or click the recording pill to stop and save.

### Options

Click **Options** next to Capture or Record, or press **O**. A checkmark shows the current choice. Use the arrow keys to move through the menu and Space or Enter to choose. On smaller displays, scroll with the wheel or arrow keys.

- **Save to** defaults to Screenshots in your Pictures folder for PNG files and Recordings in your Videos folder for MP4s. Choose Desktop, Documents or Downloads to save both types there.
- **Clipboard Only** appears under **Save to** in screenshot modes. It copies screenshots without creating files, including when you use the quick shortcuts. Framecut remembers this choice and keeps saving recordings to the selected folder. Choose a folder in screenshot mode to resume saving PNGs.
- **Timer** starts a capture immediately or after 5 or 10 seconds. Click the countdown or press Escape to cancel. Quick capture shortcuts always run immediately.
- **Show Floating Thumbnail** controls the preview after a successful capture. Turn off **Remember Last Selection** to start each time with a fresh area selection.
- **Audio Input** appears in recording modes. Choose None, Microphone (default input) or System Audio (default output monitor). Press **A** to open these choices directly. Audio starts off unless you enable **Remember Audio Source**.
- **Capture** lets you set **Show Mouse Pointer** separately for screenshots and recordings. By default, only recordings include the pointer. When saving screenshots to a folder, use **Copy to Clipboard** to choose whether to copy them too.
- In any recording mode, enable **Options → Capture → Show Mouse Clicks** to add a brief ring at each mouse press, both on screen and in the saved recording. It works with the pointer hidden. Clicks outside the capture area and on the recording pill are excluded. The setting is off by default and Framecut remembers your choice.

The recording timer starts with the first video frame. Drag the recording pill to move it or click it to stop and save.

On Debian 13 with KWin 6.3, the timer stays outside the recorded area. If the recording covers every display, the timer hides. Press **Alt+Shift+5** or **Escape** to stop and save. KWin 6.3 records windows without their title bars and may include a software cursor in screen recordings even with **Show Mouse Pointer** turned off.

Saved captures get unique names and user-only file permissions. By default Framecut also copies each PNG to the Wayland clipboard. If copying fails, the preview says “Saved only”. In **Clipboard Only** mode, a “Copy failed” preview keeps the image in memory even when successful previews are disabled. Click **Edit** while the preview is visible, then press **Ctrl+C** to retry. No file is created. Clipboard managers may keep a history of copied images. Videos are file-only.

Notifications stay visible while the pointer is over them and close six seconds after it leaves. Click a recording preview to play the video, or **Show in folder** to select the saved MP4 in your file manager. Right-click a notification to dismiss it.

Click anywhere on a screenshot notification, including **Edit**, to annotate the full-resolution capture. In Overview, the editor opens when you leave Overview. Use the toolbar or press 1 through 6 with the canvas focused to select pen, arrow, box, highlight, opaque cover or text. The editor supports color, line width, undo and redo.

- In **Clipboard Only** mode, the preview keeps the original screenshot in memory even if you copy something else. Click **Copy** or press **Ctrl+C** or **Ctrl+S** to put your edits on the clipboard. Framecut creates no screenshot or annotation file.
- For a saved screenshot, click **Save copy** or press **Ctrl+S** to save and copy a separate flattened PNG. The original stays on disk.

Close the editor to discard changes you haven't copied or saved.

## Build and test

Run as the desktop user with the installed KWin headers and libraries. The Arch builds target KWin 6.7.4 and 6.8.4. Each DEB and RPM uses the KWin version in its distribution's repositories. The KWin plugin interface is versioned, so rebuild and rerun the tests after upgrades.

```sh
make -j3
# Only needed if wl-clipboard is missing from PATH and build/
tests/clipboard-tools
make test
make demo
```

The local build needs GCC with C++23, make, Python 3, pkgconf, KWin development headers, Qt 6 base and declarative, KDE Frameworks Config, CoreAddons, GlobalAccel and WindowSystem, libdrm, libepoxy, Wayland with wayland-scanner, PipeWire and KPipeWire. Recording uses FFmpeg with libx264 or its native MPEG-4 Part 2 encoder. Audio needs Pulse support and pipewire-pulse. On compositors without Wayland data control, Framecut tries the system `wl-copy` or the existing `~/.local/lib/area-shot/wl-copy` fallback. The test tools are private to the build directory.

The tests also use dbus-run-session, qdbus6, kcmshell6 with Plasma’s kcm_keys module, kscreen-doctor, kbuildsycoca6, kwriteconfig6, kreadconfig6, desktop-file-validate, Python 3 with Pillow, the Capitaine or Breeze cursor theme, ImageMagick, ffprobe, WirePlumber, pactl and wl-paste. The optional clipboard-tools script downloads the repository's wl-clipboard package with curl, checks the SHA-256 from the existing pacman database and extracts two executables with bsdtar. It performs no package transaction. `make clean` removes the entire generated build directory, including test homes and downloaded tools.

The binaries are `build/kwin/effects/plugins/framecut.so` and `build/framecut`. The second is a companion executable invoked by the effect. Only the isolated tests load the input driver from `build/test-plugins`.

## App icon

**Layers**, the [scalable logo](assets/org.framecut.Capture.svg) with overlapping lavender panes, appears in [KDE Shortcuts](evidence/shortcuts-165.png) and on the [annotation editor in Overview](evidence/layers-overview.png). The [1024 × 1024 PNG](assets/Framecut.png) has a transparent background. See [Artwork](assets/ARTWORK.md) for the original concept and export instructions.

New installations include Layers. To apply it to an existing managed installation, run `./setup icon`. To return to the blue F, run `./setup blue-icon`. For KDE’s camera, run `./setup restore-icon`. These commands refresh the KDE service cache without reloading the effect. Reopen any windows that still show the previous icon. The next `./setup update` also upgrades the stock camera or blue F to Layers. The installer preserves a different user-supplied SVG at the target path.

## Update the installed version

From this project, run `./setup update` with the tested build and an idle, loaded Framecut. The updater saves both binaries under `~/.local/lib/framecut/versions/`, switches the helper and plugin files atomically, reloads just Framecut and checks the version and KDE action registrations. The plugin uses a new canonical filename for each release because Qt can retain a previous shared library after unload. The helper keeps its registered executable path.

On upgrades from a managed 2.1 installation, the updater replaces the three keyd function-key aliases with explicit pass-through rules. Switch windows once to refresh the mapper. It preserves unrelated rules, service settings and pre-existing custom shortcuts. If the managed block has been edited, the updater leaves it alone and reports that custom keyd mappings may still apply.

Check the running version with `qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.debug framecut version`. To list the actions, run `qdbus6 org.kde.kglobalaccel /component/framecut org.kde.kglobalaccel.Component.shortcutNames`.

## First installation

This is native code in the compositor process. A compositor crash can end a Wayland session. Save work first. Use the nested tests before trying the effect on your session. No sudo is needed.

1. Run `./setup install`. It stages the effect and companion, registers the companion's requested KDE screenshot and screencast interfaces, enables the effect for the next login, and refreshes KDE's service cache and the user systemd manager. Existing shortcut files stay in place.
2. Sign out and back in normally when convenient. The installer never replaces or restarts KWin. Confirm that the following command prints `true`.

   ```sh
   qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.isEffectLoaded framecut
   ```

3. Check the version and look for the three actions in KDE Shortcuts. If the load check fails, leave keyd alone and inspect `journalctl --user -b -u plasma-kwin_wayland.service`. Check the KWin version and OpenGL backend.
4. Only for this laptop’s documented keyd setup, run `./setup keys` and switch windows. This requires a loaded effect and the expected original keyd entries. It backs up the user file and changes only the three screenshot shortcuts under `[*]`. The rules pass through Alt+Shift+3, 4 and 5 to KDE. The system-level fallback in `/etc/keyd/clipboard.conf`, Spectacle actions and area-shot files stay in place.

The per-user installer assumes this machine's standard home paths, Plasma systemd user service and no existing custom QT_PLUGIN_PATH for that service. Its files and settings are listed below.

| Location | Purpose |
| --- | --- |
| `~/.local/lib/framecut/framecut` | Qt capture, encoding and markup helper |
| `~/.local/lib/framecut/plugins/kwin/effects/plugins/framecut.so` | KWin effect, linked to a versioned copy after an update |
| `~/.local/lib/framecut/versions/` and `~/.local/lib/framecut/rollback` | Matched helper and effect pairs, plus the previous revision identifier |
| `~/.local/lib/framecut/installed` | Installation marker |
| `$XDG_STATE_HOME/framecut/selection.ini` (normally `~/.local/state/framecut/selection.ini`) | The last palette mode, rectangle, display, spanning flag, Options settings and optional audio choice. Contains no captured pixels. |
| `~/.local/share/applications/org.framecut.Capture.desktop` | Hidden service entry with ScreenShot2 and zkde_screencast_unstable_v1 requests |
| `~/.local/share/icons/hicolor/scalable/apps/org.framecut.Capture.svg` | Scalable app icon for KDE |
| `~/.config/systemd/user/plasma-kwin_wayland.service.d/framecut.conf` | Adds the private plugin directory through QT_PLUGIN_PATH for the Plasma KWin service |
| `~/.config/kwinrc` | Sets `framecutEnabled=true` under `[Plugins]` |
| `~/.config/kglobalshortcutsrc` | KDE stores the three configurable actions under `[framecut]` |
| `~/.config/keyd/app.conf` and `~/.local/lib/framecut/keyd-before.conf` | Optional mapper change and recovery copy |

## Rollback and recovery

Stop recording first, dismiss any preview and close the editor. To return to the last installed pair, run `./setup rollback` from the project. When returning to 2.1, the updater restores the three managed keyd aliases. Switch windows to refresh them. KDE keeps your shortcut choices for a later `./setup update`. Older versions ignore those choices.

To restore just the original keys, run `./setup restore-keys` and switch windows. The script preserves edits to unrelated lines. If the shortcut block was edited since activation, it stops and identifies the backup for manual merging.

For complete removal, run `./setup remove`. It restores managed keys if needed, unloads the effect, unregisters the three Framecut actions, removes the enabled setting, saved area and managed files, and refreshes caches. Switch windows to refresh keyd. The private plugin search path leaves KWin's environment at the next normal login. Saved captures remain.

If login fails, use a text console such as Ctrl+Alt+F3, sign in as the same user and disable discovery before the next graphical login.

```sh
rm -f ~/.config/systemd/user/plasma-kwin_wayland.service.d/framecut.conf
kwriteconfig6 --file kwinrc --group Plugins --key framecutEnabled --type bool false
systemctl --user daemon-reload
```

Run `./setup remove` from this workspace once the session is available again. If keyd had been switched, restore the original two bindings from the recovery copy before relying on Spectacle and area-shot.

## Implementation

- `src/framecut.cpp` registers three QActions with KGlobalAccel under the Framecut component. For enabled number-row defaults the selection filter maps physical key codes to the corresponding KDE shortcuts. If KDE declines the shortcut, Framecut restores the original key before forwarding the event to effects and clients. The selection filter handles local controls such as Escape and Space at KWin's WindowSelector priority. The effect never takes over the active full-screen effect or toggles Overview.
- `src/layout.cpp` owns output-relative hit boxes, placement and cursor shapes. `src/overlay.cpp` draws translucent dimming, borders and small Qt-painted tiles after KWin paints the live scene. The native cursor is suppressed during selection and over passive controls. Framecut paints the themed sprite with its hotspot last and restores the native cursor on exit, timeout and unload. It skips offscreen capture views. The selector creates no client window. It blurs the areas under the bar and menu on the GPU and discards those textures after each frame.
- `src/frozen.cpp` copies the first clean display frame into a native-resolution texture per output before painting the selector. On confirmation it reads the selected pixels, joins mixed-scale outputs at the highest intersecting scale and passes the result to the helper in an anonymous file. The helper encodes the PNG outside KWin.
- `src/shot.cpp` uses KWin ScreenShot2 for desktop shortcuts, timed captures, individual windows and captures where a frozen frame is unavailable. Window picks use CaptureWindow by UUID. Overview hit testing reads the transformed Qt Quick thumbnail geometry.
- `src/record.cpp` requests an output, a window by UUID or a logical region through KDE's private Wayland screencast protocol. KPipeWire consumes the stream by object serial, or by node ID on 6.6. FFmpeg encodes H.264 with libx264 when available and falls back to MPEG-4 Part 2. Both use an MP4 container with optional AAC audio. The input queue is bounded and the last frame can be repeated while content is static. The helper finalizes the MP4 on stop and returns a thumbnail from the last available frame. An interrupted encode may leave a `.part.mp4` file.
- `src/editor.cpp` stores marks in image coordinates and renders them at the original resolution. `src/files.cpp` saves PNGs. A windowless helper in `src/clipboard.cpp` offers the PNG through Wayland’s `ext-data-control-v1` protocol until another application replaces it. This works without taking keyboard focus.

The project code is GPL-2.0-or-later. The included KDE screencast XML comes from plasma-wayland-protocols 1.23.0-1 under LGPL-2.1-or-later. The clipboard protocol XML comes from wayland-protocols 1.47. See `LICENSES/`.
