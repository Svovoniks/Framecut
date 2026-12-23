[[ "${FRAMECUT_TEST:-}" == isolated && "$HOME" == "$PWD/build/run-"* && "$XDG_RUNTIME_DIR" == /tmp/framecut-* ]] || exit 1
state desktop 1
drv move 600 400
# Use the same physical keys throughout. Russian Shift+4 is a semicolon,
# French AZERTY produces 4 and Russian Macintosh produces % (Controls on US).
for layout in 1 2 3 0; do
    keyboard_layout "$layout"
    shortcut 5
    hidden
    snap "panel$layout"
    shortcut 4
    hidden
    drag 110 120 510 380
    wait_capture
    visible
done
drv key 56 true
key 39 # US Alt+semicolon must not become a global shortcut.
drv key 56 false
visible
keyboard_layout 1
qdbus6 org.kde.kglobalaccel /kglobalaccel org.kde.KGlobalAccel.blockGlobalShortcuts true
shortcut 4
visible
qdbus6 org.kde.kglobalaccel /kglobalaccel org.kde.KGlobalAccel.blockGlobalShortcuts false
drv key 29 true
shortcut 4
drv key 29 false
visible
# Change layouts with 4 held and release the modifiers before the number.
drv key 42 true
drv key 56 true
drv key 5 true
hidden
keyboard_layout 2
drv key 56 false
drv key 42 false
drv key 5 false
key 1
visible
keyboard_layout 1
overview
wait_state KWin::OverviewEffect 1
state KWin::OverviewEffect 1
shortcut 4
hidden
key 1
visible
# A held Russian Alt+Shift+3 should dispatch exactly once.
drv key 56 true
drv key 42 true
drv key 4 true
sleep 1.6
drv key 4 false
drv key 42 false
drv key 56 false
wait_capture
state KWin::OverviewEffect 1
