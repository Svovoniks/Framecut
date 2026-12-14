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
key 57
click 560 460
sleep .7
shortcut 5
snap afterWindow
drag 740 300 1110 640
key 1
visible
state KWin::OverviewEffect 1
test -s "$HOME/.local/state/framecut/selection.ini"
