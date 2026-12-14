[[ "${FRAMECUT_TEST:-}" == isolated && "$HOME" == "$PWD/build/run-"* && "$XDG_RUNTIME_DIR" == /tmp/framecut-* ]] || exit 1
source tests/shortcut-functions.sh
check_custom
old_shortcuts_inactive
shortcut 6; hidden; key 1; visible
ctrl_alt 19; hidden; key 1; visible
# Add a shortcut to the previously disabled full-desktop action.
open_settings
click 910 213
sleep .5
snap persisted
click 875 281
sleep .5
ctrl_alt 34 # Ctrl+Alt+G
sleep 1.2
click 798 715
sleep .9
snap reenabled
close_settings
grep -F 'FramecutFullScreen=Ctrl+Alt+G,' "$HOME/.config/kglobalshortcutsrc"
overview
state KWin::OverviewEffect 1
old_shortcuts_inactive
shortcut 6; hidden; key 1; visible
ctrl_alt 19; hidden
drag 275 310 693 528
sleep .8
visible
ctrl_alt 34
sleep .85
state KWin::OverviewEffect 1
