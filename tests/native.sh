[[ "${FRAMECUT_TEST:-}" == isolated && "$HOME" == "$PWD/build/run-"* && "$XDG_RUNTIME_DIR" == /tmp/framecut-* ]] || exit 1
kscreen-doctor output.Virtual-0.scale.1.65
sleep .5
kscreen-doctor -o | grep -E 'Scale|Geometry'
drv arrow | tee "$HOME/arrow.info"
overview
drv move 400 400
shortcut 3
sleep 1.2
shortcut 5
snap native
drv move 1143 1093
hidden
snap nativeCapture
click 733 1098
key 28
sleep 1.2
state KWin::OverviewEffect 1
magick identify -ping -format '%f %wx%h\n' "$HOME"/Pictures/Screenshots/*.png
drv move 400 400
shortcut 5
click 867 1098
drv move 1143 1093
snap nativeRecord
key 28
sleep 2.7
shortcut 5
sleep 3
drv move 600 300
shortcut 5
click 816 1098 # switch the remembered recording mode back to area capture
drag 100 130 600 500
key 1
drv move 835 580
alias_key 5
snap nativeArea
key 28
sleep 1
state KWin::OverviewEffect 1
