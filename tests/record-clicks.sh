[[ "${FRAMECUT_TEST:-}" == isolated && "$HOME" == "$PWD/build/run-"* && "$XDG_RUNTIME_DIR" == /tmp/framecut-* ]] || exit 1
state desktop 1
drv move 600 400
shortcut 5
key 24
click 720 401 # Clipboard Only for screenshots must leave recording files enabled.
click 612 733
click 706 734
snap videoMenu
click 720 633 # Hide the pointer so it cannot be mistaken for a click ring.
key 1
key 28
sleep 1
click 280 300
sleep .8
key 1
wait_capture

drv move 600 400
shortcut 5
key 24
click 720 659 # Show Mouse Clicks
key 1
key 1
# Reload from disk, including the independent pointer and click choices.
kw /Effects org.kde.kwin.Effects.unloadEffect framecut
kw /Effects org.kde.kwin.Effects.loadEffect framecut
drv move 600 400
shortcut 5
key 24
snap restoredClicks
key 1
key 28
sleep 1
click 280 300
drv move 400 500
snap press
sleep .6
snap faded
right_click 280 440
sleep .55
click 235 520 # Just outside the crop. No part of a ring should be visible.
sleep .7
key 1
wait_capture

# Repeat on a whole display with fractional scaling.
kscreen-doctor output.Virtual-0.scale.1.25
sleep .5
drv move 400 300
shortcut 5
drv key 42 true; key 15; key 15; drv key 42 false # Record area -> window -> display
key 28
sleep 1
click 120 128
sleep .7
key 1
wait_capture
visible
state desktop 1
