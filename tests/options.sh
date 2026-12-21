[[ "${FRAMECUT_TEST:-}" == isolated && "$HOME" == "$PWD/build/run-"* && "$XDG_RUNTIME_DIR" == /tmp/framecut-* ]] || exit 1
state desktop 1
drv move 600 400
shortcut 5
click 702 736
click 702 375 # Documents
key 24
click 712 487 # 5 Seconds
key 24
click 800 573 # Hide thumbnail
click 800 599 # Forget selection
key 1
click 404 737
key 28
snap countdown
[[ "$(kw /Effects org.kde.kwin.Effects.debug framecut busy)" == true ]]
key 1
wait_capture
drv move 600 400
shortcut 5
key 28
click 1062 44 # Cancel with the countdown pill.
wait_capture
if compgen -G "$HOME/Documents/Screenshot*.png"; then exit 1; fi
# A quick screenshot skips the timer but still uses the selected folder.
shortcut 3
sleep 1
[[ "$(kw /Effects org.kde.kwin.Effects.debug framecut busy)" == false ]]
test -s "$HOME"/Documents/Screenshot*.png
drv move 1140 746
visible
drv move 600 400
shortcut 5
snap fresh
key 24
snap choices
key 1
key 28
sleep 1
[[ "$(kw /Effects org.kde.kwin.Effects.debug framecut busy)" == true ]]
wait_capture
drv move 1140 746
visible
# At a logical 600x400 the menu scrolls. Up wraps to Copy to Clipboard.
kscreen-doctor output.Virtual-0.scale.2
sleep .5
drv move 100 120
shortcut 5
key 24
key 103
snap shortMenu
key 1
key 1
visible
