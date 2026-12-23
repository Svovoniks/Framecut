[[ "${FRAMECUT_TEST:-}" == isolated && "$HOME" == "$PWD/build/run-"* && "$XDG_RUNTIME_DIR" == /tmp/framecut-* ]] || exit 1
# A previously assigned Alt+% stays with KDE Overview. The French physical
# key cannot revive the unchecked default, and the Russian Alt+; still wins.
keyboard_layout 2
shortcut 5
visible
state desktop 1
keyboard_layout 1
shortcut 4
sleep .75
state KWin::OverviewEffect 1
visible
keyboard_layout 0
shortcut 5
sleep .75
state desktop 1
shortcut 5
sleep .75
state KWin::OverviewEffect 1
alias_key 5
hidden
key 1
visible
grep -F 'Overview=Alt+%\tAlt+;,' "$HOME/.config/kglobalshortcutsrc"
grep -F 'FramecutControls=Meta+Shift+F11,' "$HOME/.config/kglobalshortcutsrc"
# A held shortcut must take exactly one screenshot, despite keyboard repeat.
drv key 56 true
drv key 42 true
drv key 4 true
sleep 1.65
drv key 4 false
drv key 42 false
drv key 56 false
sleep .7
state KWin::OverviewEffect 1
