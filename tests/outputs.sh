[[ "${FRAMECUT_TEST:-}" == isolated && "$HOME" == "$PWD/build/run-"* && "$XDG_RUNTIME_DIR" == /tmp/framecut-* ]] || exit 1
kscreen-doctor output.Virtual-0.scale.1.65 output.Virtual-1.position.1200,0
sleep .5
drv output Virtual-0
drv move 320 220
shortcut 4
drv move 100 100
drv button true
drv move 500 300
snap scaled
drv button false
sleep .7
shortcut 4
drv move 1100 300
drv button true
drv move 1300 450
drv output Virtual-1
snap across
drv button false
sleep .7
shortcut 3
sleep 1.2
magick identify -ping -format '%f %wx%h\n' "$HOME"/Pictures/Screenshots/*.png
overview
state KWin::OverviewEffect 1
drv output Virtual-0
drv move 700 410
shortcut 4
drv move 150 100
drv button true
drv move 550 300
snap scaledOverview
drv button false
sleep .8
state KWin::OverviewEffect 1
# The second display has a nonzero global origin and a different scale.
drv arrow | tee "$HOME/arrow.info"
drv output Virtual-1
drv move 1700 480
shortcut 5
drv move 2403 1249
hidden
snap secondButton
click 1992 1254
click 2411 1254
sleep 1
visible
state KWin::OverviewEffect 1
# The area follows the display it was drawn on when the pointer changes displays.
drv move 1700 480
shortcut 5
click 2076 1254 # switch the remembered display mode back to area
drag 1300 120 1836 430
key 1
drv move 410 230
alias_key 5
snap secondReopen
drag 1100 430 1400 690
key 1
drv move 620 242
shortcut 5
snap seamRight
drv output Virtual-0
snap seamLeft
key 1
visible
state KWin::OverviewEffect 1
# Removing the owner must leave a reachable selection on the remaining output.
overview
state desktop 1
kscreen-doctor output.Virtual-1.disable
sleep .55
drv move 620 242
shortcut 5
snap singleFallback
key 1
visible
state desktop 1
