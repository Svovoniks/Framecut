# Framecut verification

## GitHub release checks

The [build workflow](.github/workflows/release.yml) runs on pushes to `main`, version tags and manual runs. Each Arch matrix entry pairs a KWin version with a dated Arch Linux package archive and a pinned Arch container image. When adding a target, check the package versions in the build log and update the expected number of downloads in the publish step.

Each Arch build runs the layout test and packages the binaries. [The archive test](tests/release) unpacks the download, checks the libraries, rejects mismatched KWin and CPU targets, then runs the Overview, keyboard layout and installation scenarios in private Wayland sessions. The input driver stays outside the download. To repeat these checks on an existing download, build the test tools with `make test-build` on a matching system and run `tests/release /path/to/Framecut-….tar.gz` from the repository root.

The [native package jobs](.github/build-native) compile against KWin headers from Debian 13, Ubuntu 26.04, Ubuntu 26.10 and Fedora 45 in pinned containers with current distribution packages. Each runs the layout tests, builds the archive payload with [tools/package-native](tools/package-native), installs the DEB or RPM via the package manager and runs `framecut check` as an ordinary user. The check verifies the installed KWin version and resolves dynamic symbols in both binaries. It leaves the desktop user's installation untouched.

To publish a release, set `KPlugin.Version` in [src/framecut.json](src/framecut.json) to a new three-part version, push the commit to `main` and check all six builds in [Actions](https://github.com/Svovoniks/Framecut/actions/workflows/release.yml). From that tested commit, run

```sh
version=$(python3 -c 'import json; print(json.load(open("src/framecut.json"))["KPlugin"]["Version"])')
git tag -a "v$version" -m "Framecut $version"
git push origin "refs/tags/v$version"
```

GitHub rebuilds the tag, checks each DEB's package version against its filename and publishes both archives, all three DEBs and the RPM with `SHA256SUMS` to [Releases](https://github.com/Svovoniks/Framecut/releases) only after all six builds pass. Branch runs leave temporary artifacts in Actions.

## Selector and Options menu

`tests/nested freeze` moves an animated window between opening the selector and starting the drag. It checks that the screenshot shows the window at its original position, that switching to display capture retains the frozen image, and that recording mode resumes motion. Switching back must freeze a new frame. The Overview, mixed-scale and native-resolution scenarios compare the saved pixels with the interior of the selection.

[The current selector](assets/options-menu.png) groups choices by capture mode. `tests/nested options` checks the save folder, menu checkmarks, hiding previews, disabling selection memory, countdown cancellation with Escape and a click, delayed capture, immediate shortcuts and keyboard scrolling at 600 × 400 logical pixels. The cursor scenarios use Breeze when Capitaine is unavailable and check the active theme against the configured theme.

`tests/nested clipboard` checks **Clipboard Only** after reloading the effect. It reads PNGs from the Wayland clipboard for toolbar, region, window and desktop captures. It replaces the clipboard before clicking a preview, copies an annotation with Ctrl+S, undoes it and checks that Ctrl+C reproduces the original pixels at full resolution. It verifies that Framecut creates no screenshot directory or annotation file. The test starts with an existing clipboard owner and a failing `wl-copy`. It checks repeated pastes, disables both clipboard methods with successful previews hidden, then retries through Edit and compares the result with the original selection. It also checks right-click dismissal, deferred editing in Overview, changing the recording folder and restoring the previous file-only preference.

`tests/nested record-clicks` checks the **Show Mouse Clicks** toggle before and after an effect reload. With the pointer hidden, it checks the live display and decodes three MP4s to verify that click rings appear and fade at the correct positions for an area and a scaled display. It also checks that disabling the option or clicking outside the area leaves no mark.

`tests/nested record-window` records a single Qt client on the desktop and from Overview. It moves, resizes and covers the window, then decodes both videos to check the original frame size, aspect ratio, click positions, audio and isolation from other windows. It checks automatic saving when the selected window closes.

## Framecut 2.2 on CachyOS

The following results and the files under [evidence](evidence/) document the original 2.2 build. For a published download, use the checksums attached to its own release.

Tested on 14 December 2026 on CachyOS with KWin 6.7.4, KGlobalAccel 6.28.0, Qt 6.11.1, KPipeWire 6.7.4, PipeWire 1.6.8 and FFmpeg 9.0.1. The application was rebuilt from source. `make test` exercises 19 separate virtual KWin sessions and a standalone layout test. `make demo` records a further session with an animated stopwatch.

[Watch the Overview recording](evidence/overview-demo.mp4) · [See the pointer at 165%](evidence/toolbar-165.png) · [Read the run log](evidence/tests.log) · [Play the recorded region and test tone](evidence/region-with-tone.mp4)

## KDE Shortcuts

[Framecut in System Settings](evidence/shortcuts.png) shows all three actions with their defaults. The screenshot comes from the full System Settings application in an isolated session. The regression test opens the same KDE module with `kcmshell6 kcm_keys`, types “framecut” into the filter, opens each row, records new key combinations and clicks Apply. It checks the resulting configuration, key events, images and video. The UI coordinates assume the fixture’s English locale, default theme, 1200 × 800 display and Plasma 6.7.4.

On the US layout KDE consumes Shift when producing a symbol. Its editor saves Alt+Shift+3 as `Alt+#`, Alt+Shift+4 as `Alt+$` and Alt+Shift+5 as `Alt+%`. Defaults use KDE’s spelling. The tests exercise physical number-row scan codes and Meta+Shift+F9 through F11 independently. Disabling the six original bindings and reassigning the controls also changes the shortcut for stopping a recording.

An additional offline check used the keyd v2.6.0 keyboard engine and test harness with this laptop’s system configuration and mapper profiles. Pressing Alt first or Shift first yielded the same intended chord in the default, Chrome, Ghostty, Konsole and Alacritty profiles. All 30 sequences passed unchanged. Another 50 sequences for clipboard, editing, application and navigation keys produced identical output before and after the migration. A temporary copy of the mapper configuration also retained its file mode and group through migration, rollback, restore and reactivation. A hand-edited block was left alone. No test took control of a physical input device.

## Framecut icon

The [100% light](evidence/shortcuts.png) and [165% dark](evidence/shortcuts-165.png) captures show Layers in separate virtual Plasma sessions. The dark session opened Shortcuts with the old blue icon first, then reopened it after switching to Layers. The settings and markup tests check both shades of lavender in the rendered UI. The [editor in Overview](evidence/layers-overview.png) shows the new mark at two sizes. [Qt SVG rendering results](evidence/icon-tests.log) cover 12 sizes from 16 to 1024 pixels, including the contrast between panes, the glint and transparent corners.

`tests/nested install` checks KDE lookup, switching to the blue F and back, restoring the camera, rejecting symlinks, applying the icon twice and removing it on uninstall. `tests/nested upgrade` checks that conflicting artwork stops the migration before binaries change and verifies upgrades from both the camera and the blue F. On the running desktop, `kiconfinder6 org.framecut.Capture` resolved the same Layers SVG. The running KWin process, desktop entry, shortcut configuration, saved area, rollback file and binaries stayed unchanged.

To repeat the standalone size, color and transparency checks with Qt SVG after building, run

```sh
c++ -std=c++23 -Wall -Wextra -o build/icon-test tests/icon.cpp $(pkg-config --cflags --libs Qt6Svg)
QT_LOGGING_RULES='*.info=true' QT_FORCE_STDERR_LOGGING=1 QT_FATAL_WARNINGS=1 build/icon-test assets/org.framecut.Capture.svg
```

## Remembered mode and area

The tests use real KWin input events and check the highlighted mode and all four edges of the selected area in the output framebuffer. They also check the dimensions of PNGs taken from restored selections. A second KWin process with a new session bus and runtime directory reopens the same private home to test persistence of the recording mode, area and opt-in audio source.

## Cursor and layout regression

The original palette painted after KWin’s software cursor, so the pointer was nearly invisible under the controls. Control positions also omitted their vertical offsets. The new implementation shares screen coordinates between hit testing and rendering, and paints the desktop theme’s arrow as the last element of the display pass. It uses a crosshair outside controls, a hand over movable regions and directional resize cursors on the edges. Any capture output is produced separately.

The test driver obtains the theme arrow and hotspot directly from KWin. The checks sample the final display framebuffer at the input coordinates and compare the opaque outline and fill against that sprite. The current tests exercise all six modes, close, Options, Capture, Record, the audio list, the opposite-side palette and a visible tooltip. The three cursor sessions contribute 45 comparisons. Additional samples cover the laptop geometry, the second display, Edit on a thumbnail, the Stop badge and plugin reloads. A visible hover background alone cannot satisfy the check.

The current layout test covers 480 placements across ten logical sizes from 320 × 240 through 3440 × 1440, four origins including negative coordinates, both toolbar sides and all six modes. It checks control bounds, center alignment, corner hit testing, overlap, menu placement, pointer avoidance and disabled hit targets while dragging. The original five-mode test also ran with AddressSanitizer and UndefinedBehaviorSanitizer.

## Isolation

The tests use temporary home directories under `build/run-*`, a private session bus without service activation, an independent Wayland socket, a virtual OpenGL KWin and a private KDE service cache. Only the test driver has input injection and display readback. Its factory requires both KWin’s virtual backend and the test environment. It is excluded from installation. Media cases start private PipeWire, pipewire-pulse and WirePlumber processes. A virtual sink and its monitor supply a 623 Hz tone. The physical microphone and desktop sound are never sampled.

The tests feed keyboard and pointer events through KWin’s input pipeline. A live, animated Qt client is the one window in Overview. Pixel checks compare frames inside the selection while the outline stays in place. The scripts check KWin’s full-screen effect transitions, file sizes and permissions, actual clipboard bytes, decoded video frames, audio content and stream durations. Captures contain no real desktop material.

## Reproducing the scenarios

Run `make test` using the [build instructions](README.md) or invoke the individual commands below after building their prerequisites. Each run prints the path to its temporary home and KWin log.

| Command | Result checked |
| --- | --- |
| `tests/nested settings` | In KDE's Shortcuts editor, disabled full capture, set Ctrl+Alt+R for regions and Alt+Shift+6 for controls, then checked all six old keys were inactive. Switched modes from a running selection and verified a 400 × 262 crop. Stopped a recording with the new shortcut while Overview remained live. A second KWin read the saved configuration, verified the disabled action and both replacements, then enabled full capture with Ctrl+Alt+G and produced a 418 × 218 region and a 1200 × 800 desktop image. |
| `tests/nested shortcuts` | Switches between US, Russian, French AZERTY and Russian Macintosh. Checks the controls and a 400 × 260 region on each layout, a layout switch while holding 4, blocked shortcuts, extra modifiers and a held full-screen shortcut in Overview. |
| `tests/nested conflict` | Preassigns `Alt+%` and `Alt+;` to Overview. Checks that Overview keeps both shortcuts, the unchecked Controls default stays off in French and Meta+Shift+F11 still opens the controls. Holding the full-screen binding for 1.65 seconds produces exactly one screenshot. |
| `tests/nested cursor`, `tests/nested cursor125 --width 1500 --height 1000`, `tests/nested cursor165 --width 1980 --height 1320` | Theme pixels at 100%, 125% and 165%, desktop and Overview, opposite-side opening, audio popup, corner dragging and native cursor restoration. |
| `tests/nested interaction` | Moves and resizes a 480 × 320 region, switches modes and dismisses menus without capturing. Checks the Options toggles, cursor inclusion and preservation of the clipboard when copying is off. Exercises reverse dragging, cancellation and unload during selection. |
| `tests/nested remember` | Drew, moved and resized a 485 × 310 rectangle. Its coordinates survived Escape, an interrupted drag, a quick area shot, an area capture, a display capture and a window capture. The next KWin session restored a 370 × 340 rectangle, fitted it at 125% scaling and recovered its original coordinates in Overview when scaling returned to 100%. |
| `tests/nested suite` | Alt+Shift+3, 4 and 5, Space, Escape, toolbar clicks and clipboard captures. A 570 × 480 region kept animating in Overview. The system audio selection produced a 720 × 468 H.264 and AAC recording. The editor saved a new image. |
| `tests/nested record` | Records a 1200 × 800 display without audio and a 660 × 378 area with the default input. Drags the timer, checks the shadows across partial repaints, clicks to stop, hovers past expiry and verifies the exact MP4 sent to an isolated FileManager1 service. Also checks Escape, mode restoration and the default audio reset. |
| `tests/nested outputs --scale 1.65 --output-count 2` | Mixed 165% and 100% outputs. A 400 × 200 selection gave 660 × 330 on the desktop and in Overview. A seam crossing gave 330 × 248. Workspace capture produced 5247 × 2178. The second monitor’s toolbar and pointer aligned and a single-display capture gave 1980 × 1320. The menu restored a second-display selection and a cross-display selection. After an explicit exit from Overview, disabling the second virtual output produced a fully visible fallback on the first. |
| `tests/nested native --width 3072 --height 1920` | At 165%, KWin reported the laptop’s 1862 × 1164 logical geometry. The workspace screenshot, single-screen screenshot and screen recording were each exactly 3072 × 1920. Both primary buttons showed the expected cursor. A restored 500 × 370 logical area produced an 825 × 611 PNG. |
| `tests/nested window` | Selected the same 560 × 396 decorated window on the desktop and from its Overview thumbnail. Editing waited for the test to leave Overview. |
| `tests/nested markup` | Placed six distinct marks, including actual text input. Saved after each undo and redo. All 13 clipboard results matched the corresponding files. The original stayed unchanged, and undoing all marks restored its bytes. |
| `tests/nested recovery` | Changes output scale with a menu open, temporarily removes the helper and simulates clipboard failure. Checks the saved PNG, the status, hover past expiry, automatic dismissal after leaving and a later successful clipboard capture. The single expected missing-helper error is asserted. |
| `tests/nested install` | Verified three keyd pass-through rules, service entry validation, byte-for-byte keyd fixture restoration and clean uninstall, including removal of KDE actions while retaining Overview. |
| `tests/nested upgrade` | Refused an update during selection. Switched from the prior build, rolled back and reapplied the release. Checked version, paired files, KWin PID, input, active Overview, keyd migration in both directions, the original backup, clipboard capture and removal. The release rehearsal used the installed 2.1 binaries in `build/previous`. A clean checkout builds a distinct test fixture instead. |
| `tests/nested startup` | A new KWin discovered the versioned plugin symlink on startup. Verified the version, live Overview drag, alias toolbar and pointer. |

`make demo` records the isolated compositor’s display pass at a nominal 20 fps, so the screenshot controls are visible. At the end, the demo resizes the recording area, dismisses the palette and reopens it with the same rectangle selected. The actual recorder produces a separate video without these controls.

## Installed copy

After the 14 December update, the live KWin process reported Framecut 2.2 and kept its process ID. The installed binaries matched the tested files. The previous 2.1 pair was verified against the rollback copy. KDE resolved all six default key combinations to the expected Framecut actions. The configuration diff added only the Framecut group in kglobalshortcutsrc and replaced the three keyd aliases with pass-through rules in app.conf. The service files, system fallback, original keyd backup, helper, saved area and other shortcuts were unchanged.

The three commands below launched five more private KWin sessions using the installed plugin and a byte-identical copy of the helper at the private registered path. They repeated the settings and persistence checks and verified selection restoration after changing scale and at the laptop’s native resolution. They sent no keystrokes to the user's desktop and left its clipboard and saved area untouched.

```sh
tests/nested --installed settings
tests/nested --installed remember
tests/nested --installed native --width 3072 --height 1920
```

## Known limits

- A development probe that wrote a manually encoded shortcut to the private session bus caused the test KWin process to exit. KDE’s own editor sends a different encoding. All release scenarios for remapping drive the real editor, and the installer and effect never synthesize those writes.
- An early virtual-session attempt crashed in KWin's Qt Quick Overview initialization when started with `--no-kactivities`. Leaving normal activity support enabled resolved it. The virtual environment can still log missing Activity Manager data, Qt Quick texture warnings and shutdown messages. The successful runs checked the rendered pixels independently.
- All input, screenshots, recording, clipboard and fault injection tests for this release ran inside the private compositor. Physical keyboard and pointer input, physical audio devices, live monitor hotplug, lock-screen interaction, HDR, rotation, stylus and touch gestures remain untested. The login check uses a fresh virtual KWin with the same versioned plugin layout.
- KWin's effect ABI and Overview's Qt Quick thumbnail properties are version-specific. A new KWin version can reject the plugin or change window hit testing. Restore the original shortcuts before upgrading, then rebuild and retest. The Wayland screencast interface requires version 6 with KPipeWire 6.7 and later, or version 5 with KPipeWire 6.6. Only OpenGL compositing is supported.
- The recording path targets 30 fps using software H.264. High-resolution recordings can consume substantial CPU and memory bandwidth. It pads odd dimensions to even sizes and can drop frames under load. It records one audio source at a time. The full-workspace still uses KWin's highest overlapping scale, so lower-density displays may be resampled. Select one display to keep its native size.
- The overlay accepts mouse and keyboard input. A selection times out after about two minutes. A new capture waits for the current operation to finish. Lock and output-removal handlers cancel selection and request recording stop. Stop recording before unloading the effect to allow MP4 finalization.
