[[ "${FRAMECUT_TEST:-}" == isolated && "$HOME" == "$PWD/build/run-"* && "$XDG_RUNTIME_DIR" == /tmp/framecut-* ]] || exit 1
state desktop 1
drv move 600 400
shortcut 5
key 24
click 715 685 # Disable copying when saving files.
click 715 573 # Hide successful previews.
click 715 401 # Clipboard Only
key 28
wait_capture
# An unavailable clipboard must produce an error even with thumbnails off.
kw /Effects org.kde.kwin.Effects.activeEffects | grep -qx framecut
[[ ! -e "$HOME/Pictures/Screenshots" ]]
right_click 1130 744
rm "$HOME/disabled-clipboard/wl-copy"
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
snap clipboardPreview
# The thumbnail owns its capture, even after another app replaces the clipboard.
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
