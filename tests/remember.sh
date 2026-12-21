[[ "${FRAMECUT_TEST:-}" == isolated && "$HOME" == "$PWD/build/run-"* && "$XDG_RUNTIME_DIR" == /tmp/framecut-* ]] || exit 1
state desktop 1
drv move 770 400
shortcut 5
drag 110 105 530 370
drag 260 195 295 240
drag 565 415 630 460
drv move 710 425
snap chosenArea
key 1
visible
alias_key 5
snap afterEscape
# A cancelled drag cannot replace the last finished one.
drv move 30 55
drv button true
drv move 810 555
key 1
drv button false
visible
# A quick region shot must not overwrite the palette's area.
shortcut 4
drag 210 210 317 292
sleep .7
overview
state KWin::OverviewEffect 1
shortcut 5
snap overviewArea
key 28
sleep .7
drv move 702 403
shortcut 5
snap afterCapture
click 402 733
key 28
sleep .7
drv move 702 403
shortcut 5
snap afterDisplay
click 485 733
snap areaAfterDisplay
key 57
click 560 460
sleep .7
shortcut 5
snap afterWindow
click 485 733
snap areaAfterWindow
drag 740 300 1110 640
click 619 735 # Record region persists even when the palette is cancelled.
key 24 # O
key 103 # up wraps to Remember audio source
key 57
key 1
key 30; key 108; key 28 # microphone
key 1
visible
state KWin::OverviewEffect 1
test -s "$HOME/.local/state/framecut/selection.ini"
