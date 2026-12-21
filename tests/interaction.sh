[[ "${FRAMECUT_TEST:-}" == isolated && "$HOME" == "$PWD/build/run-"* && "$XDG_RUNTIME_DIR" == /tmp/framecut-* ]] || exit 1
state desktop 1
drv move 600 400
shortcut 5
hidden
# Replace the selection and resize all four edges. Move without changing the extents.
drag 100 110 510 410
drag 100 200 120 200
drag 230 110 230 130
drag 510 220 600 220
drag 350 410 350 450
drag 350 200 410 230
snap moved
# Change modes and use the audio picker without losing the selection or starting a recording.
click 612 733
key 30; key 108; key 28  # A, down, enter
snap micKeyboard
key 30; key 108; key 1
snap micCancel
click 708 733
click 818 733 # only dismiss the menu
hidden
drv key 42 true; key 15; drv key 42 false; key 15
click 497 734
key 57; key 57
snap back
drag 819 735 998 580 # release outside capture
hidden
click 639 728 # inert toolbar background
hidden
click 817 734
sleep .7
visible
drv move 1140 746
hidden
snap hover
right_click 1140 746
visible
state desktop 1
# Keep the previous clipboard, include the pointer and dismiss Options with
# a click on Capture. Only the subsequent Enter should start a capture.
drv move 600 400
shortcut 5
click 706 734
snap options
click 768 685 # Copy to Clipboard
click 768 659 # Show Mouse Pointer
click 817 734
hidden
drv move 230 225
key 28
wait_capture
timeout 3 wl-paste --type image/png --no-newline > "$HOME/unchanged.png"
right_click 1140 746
# Draw through the toolbar. All control hit targets disappear during a drag.
drv move 600 400
shortcut 5
key 24
snap optionsRestored
key 1
drv move 105 480
drv button true
drv move 813 728
snap through
drv button false
snap repositioned
click 342 67
visible
state desktop 1
overview
state KWin::OverviewEffect 1
shortcut 4
click 275 275 # empty click must not capture or dismiss
hidden
drag 730 510 225 220 # reverse
sleep .7
visible
drv move 1104 694
hidden
right_click 1104 694
visible
state KWin::OverviewEffect 1
# A pointer release after cancel must not leak into Overview.
for i in {1..5}; do
    drv move 620 422
    shortcut 4
    hidden
    drv button true
    drv move 422 372
    key 1
    drv button false
    visible
    alias_key 5
    hidden
    right_click 505 331
    visible
done
state KWin::OverviewEffect 1
shortcut 5
key 15; key 15; key 15
key 30; key 103; key 28
snap systemKeyboard
key 1
visible
# Even an explicit plugin unload mid-selection must release the cursor.
shortcut 4
hidden
kw /Effects org.kde.kwin.Effects.unloadEffect framecut
visible
kw /Effects org.kde.kwin.Effects.loadEffect framecut
shortcut 5
hidden
key 1
visible
state KWin::OverviewEffect 1
