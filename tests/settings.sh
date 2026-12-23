[[ "${FRAMECUT_TEST:-}" == isolated && "$HOME" == "$PWD/build/run-"* && "$XDG_RUNTIME_DIR" == /tmp/framecut-* ]] || exit 1
source tests/shortcut-functions.sh
open_settings
click 910 310
drv move 689 598
sleep .4
snap settings
# Controls: replace both defaults with Alt+Shift+6.
click 535 369
click 535 395
click 873 374
sleep .5
shortcut 6
sleep 1.2
# Region: replace both defaults with Ctrl+Alt+R.
click 910 261
sleep .5
click 535 322
click 535 348
click 873 327
sleep .5
ctrl_alt 19
sleep 1.2
# Desktop: uncheck both defaults and leave the action empty.
click 910 213
sleep .5
click 535 276
click 535 302
sleep .4
click 798 715 # Apply
drv move 692 586
sleep 1
snap applied
check_custom
close_settings
keyboard_layout 2
old_shortcuts_inactive
keyboard_layout 0
old_shortcuts_inactive
drv move 600 400
shortcut 6
hidden
snap customPanel
# Switch modes with the newly assigned shortcut while the panel is open.
ctrl_alt 19
hidden
drag 160 128 560 390
sleep .75
visible
right_click 1137 747
overview
state KWin::OverviewEffect 1
old_shortcuts_inactive
ctrl_alt 19
hidden
shortcut 6
hidden
snap customOverview
click 536 731
key 28
sleep 1.65
shortcut 5
alias_key 5
sleep .65
[[ "$(kw /Effects org.kde.kwin.Effects.debug framecut busy)" = true ]]
shortcut 6
sleep 1.6
[[ "$(kw /Effects org.kde.kwin.Effects.debug framecut busy)" = false ]]
state KWin::OverviewEffect 1
