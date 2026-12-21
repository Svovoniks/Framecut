[[ "${FRAMECUT_TEST:-}" == isolated && "$HOME" == "$PWD/build/run-"* && "$XDG_RUNTIME_DIR" == /tmp/framecut-* ]] || exit 1
source tests/probe.sh
timeout 3 wl-paste --type image/png --no-newline > "$HOME/clipboard.png"
cmp "$HOME"/Pictures/Screenshots/*.png "$HOME"/clipboard.png
shortcut 4
key 57
drv move 530 460
snap window
click 530 460
sleep .6
snap thumb
state KWin::OverviewEffect 1
shortcut 3
sleep .7
state KWin::OverviewEffect 1
shortcut 5
click 612 733
snap video
click 708 733
click 684 573
snap sound
click 818 734
sleep 2
snap recording
shortcut 5
sleep 1.5
state KWin::OverviewEffect 1
overview
state desktop 1
shortcut 4
drv move 200 160
drv button true
drv move 650 525
snap regular
drv button false
sleep .7
snap regularthumb
drv move 1140 746
hidden
snap editHover
drv move 740 488
visible
click 1030 680
sleep .9
snap editor
state desktop 2
drv move 460 275
drv button true
drv move 560 335
drv move 670 365
drv button false
drv key 29 true
key 44 # undo
drv key 42 true
key 44 # redo
drv key 42 false
key 31 # save a copy
drv key 29 false
sleep .7
snap annotated
timeout 3 wl-paste --type image/png --no-newline > "$HOME/edited-clipboard.png"
cmp "$HOME"/Pictures/Screenshots/Annotated*.png "$HOME/edited-clipboard.png"
