[[ "${FRAMECUT_TEST:-}" == isolated && "$HOME" == "$PWD/build/run-"* && "$XDG_RUNTIME_DIR" == /tmp/framecut-* ]] || exit 1
state desktop 1
drv move 370 400
alias_key 5
hidden
snap afterLogin
key 30
snap rememberedAudio
key 1
click 485 733
key 1
kscreen-doctor output.Virtual-0.scale.1.25
sleep .55
drv move 220 205
shortcut 5
snap clamped
key 1
kscreen-doctor output.Virtual-0.scale.1
sleep .55
overview
state KWin::OverviewEffect 1
shortcut 5
snap layoutRestored
key 28
sleep .8
visible
state KWin::OverviewEffect 1
