[[ "${FRAMECUT_TEST:-}" == isolated && "$HOME" == "$PWD/build/run-"* && "$XDG_RUNTIME_DIR" == /tmp/framecut-* ]] || exit 1
state desktop 1
# Start with a real clipboard owner. A focus-dependent implementation can
# think it succeeded while pasting still returns the previous item.
printf 'previous item' | PATH="$PWD/build:/usr/bin:/bin" wl-copy --type text/plain
drv move 600 400
shortcut 5
key 24
click 715 685 # Disable copying when saving files.
click 715 573 # Hide successful previews.
click 715 401 # Clipboard Only
key 28
wait_capture
# wl-copy is unavailable. Exercise native data control with and without a thumbnail.
timeout 3 wl-paste --type image/png --no-newline > "$HOME/noThumbnail.png"
[[ ! -e "$HOME/Pictures/Screenshots" ]]
if kw /Effects org.kde.kwin.Effects.activeEffects | grep -qx framecut; then exit 1; fi
# Lose both clipboard transports. Even with thumbnails disabled the
# error card must preserve the actual frozen image for an editor retry.
disable_wayland_copy
drv move 600 400
shortcut 5
drv move 120 80
snap beforeFailure
key 28
wait_capture
restore_wayland_copy
timeout 3 wl-paste --type image/png --no-newline | cmp - "$HOME/noThumbnail.png"
click 1040 675
sleep .65
state desktop 2
drv key 29 true; key 46; drv key 29 false
sleep .45
timeout 3 wl-paste --type image/png --no-newline > "$HOME/retried.png"
drv key 56 true; key 62; drv key 56 false
sleep .4
state desktop 1
kw /Effects org.kde.kwin.Effects.unloadEffect framecut
kw /Effects org.kde.kwin.Effects.loadEffect framecut

read_png() {
    wait_capture
    timeout 3 wl-paste --type image/png --no-newline > "$HOME/$1.png"
    [[ ! -e "$HOME/Pictures/Screenshots" ]]
}
drv move 600 400
shortcut 5
key 24
snap clipboardMenu
click 715 599 # Show thumbnails again.
key 1
key 28
read_png area
timeout 3 wl-paste --type image/png --no-newline | cmp - "$HOME/area.png"
snap clipboardPreview
# The thumbnail owns its capture, even after another app replaces the clipboard.
rm "$HOME/disabled-clipboard/wl-copy"
printf 'replacement' | wl-copy --type text/plain
click 1040 675
visible
sleep .8
state desktop 2
snap clipboardEditor
[[ "$(timeout 3 wl-paste --type text/plain --no-newline)" == replacement ]]
drag 420 350 680 450
drv key 29 true; key 31; drv key 29 false # Ctrl+S copies the annotation.
sleep .35
read_png edited
drv key 29 true; key 44; key 46; drv key 29 false # Undo and Ctrl+C.
sleep .35
read_png restored
drv key 29 true; drv key 42 true; key 44; drv key 42 false; drv key 29 false # Redo
click 1075 80 # Copy
sleep .35
timeout 3 wl-paste --type image/png --no-newline | cmp - "$HOME/edited.png"
drv key 56 true; key 62; drv key 56 false # Alt+F4
sleep .5
state desktop 1

shortcut 4
drag 200 140 628 444
read_png region
right_click 1140 746
visible
sleep .6
state desktop 1
shortcut 4
key 57
click 530 460
read_png window
shortcut 5
click 612 733
key 24
snap recordingMenu
click 715 237 # Change the recording folder to Documents.
key 1
overview
shortcut 3
read_png desktop
click 1140 746 # Edit waits until the user leaves Overview.
sleep .3
state KWin::OverviewEffect 1
overview
sleep .6
state desktop 2
drv key 56 true; key 62; drv key 56 false
sleep .5
state desktop 1
[[ -z "$(find "$HOME" \( -name 'Screenshot*.png' -o -name 'Annotated*.png' \) -print -quit)" ]]

# Choosing a screenshot folder again restores the previous file-only preference.
drv move 600 400
shortcut 5
click 483 733
key 24
key 108
key 28
key 24
snap fileMenu
key 1
key 28
wait_capture
timeout 3 wl-paste --type image/png --no-newline | cmp - "$HOME/desktop.png"
