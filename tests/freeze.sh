[[ "${FRAMECUT_TEST:-}" == isolated && "$HOME" == "$PWD/build/run-"* && "$XDG_RUNTIME_DIR" == /tmp/framecut-* ]] || exit 1
state desktop 1
drv move 100 100
shortcut 4
snap beforeDrag
# Move the actual client away after the shortcut and before dragging.
drv placeWindow 10 10 560 396
sleep .3
drag 180 120 990 640
wait_capture
right_click 1140 746
snap resumed
drv placeWindow 320 200 560 396
sleep .3
drv move 150 150
shortcut 5
snap areaStart
click 401 734
drv move 1100 550
snap fullStart
sleep .35
snap fullLater
key 28
wait_capture
right_click 1140 746
# Switching to recording restores motion. Switching back takes a fresh frame.
drv move 100 100
shortcut 5
click 536 734
drv move 1100 550
snap liveStart
sleep .35
snap liveLater
click 483 734
drv move 1100 550
snap areaAgain
sleep .35
key 28
wait_capture
visible
