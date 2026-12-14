[[ "${FRAMECUT_TEST:-}" == isolated && "$HOME" == "$PWD/build/run-"* && "$XDG_RUNTIME_DIR" == /tmp/framecut-* ]] || exit 1
shortcut 4
key 57
click 586 400
sleep .65
state desktop 1
overview
shortcut 4
key 57
click 500 420
sleep .65
click 1040 687
sleep .3
state KWin::OverviewEffect 1
snap queued
overview
sleep .6
state desktop 2
snap deferred
