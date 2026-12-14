[[ "${FRAMECUT_TEST:-}" == isolated && "$HOME" == "$PWD/build/run-"* && "$XDG_RUNTIME_DIR" == /tmp/framecut-* ]] || exit 1
# A previously assigned Alt+% (Alt+Shift+5) stays with KDE Overview. KDE
# should show that default as unchecked and retain the other shortcut.
shortcut 5
sleep .75
state KWin::OverviewEffect 1
visible
alias_key 5
hidden
key 1
visible
grep -F 'Overview=Alt+%,' "$HOME/.config/kglobalshortcutsrc"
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
