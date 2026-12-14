[[ "${FRAMECUT_TEST:-}" == isolated && "$HOME" == "$PWD/build/run-"* && "$XDG_RUNTIME_DIR" == /tmp/framecut-* ]] || exit 1
state desktop 1
overview
wait_state KWin::OverviewEffect 1
state KWin::OverviewEffect 1
snap initial
shortcut 4
drv move 230 130
drv button true
drv move 800 610
sleep .2
state KWin::OverviewEffect 1
snap during
sleep .45
snap later
drv button false
sleep .6
wait_capture
state KWin::OverviewEffect 1
shortcut 4
drv move 400 350
drv button true
drv move 590 510
key 1
drv button false
sleep .3
state KWin::OverviewEffect 1
snap cancelled
shortcut 5
snap panel
key 1
