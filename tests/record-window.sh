[[ "${FRAMECUT_TEST:-}" == isolated && "$HOME" == "$PWD/build/run-"* && "$XDG_RUNTIME_DIR" == /tmp/framecut-* ]] || exit 1
state desktop 1
drv move 600 400
shortcut 5
click 578 733
click 100 200 # Empty desktop cannot become a recording target.
hidden
click 704 733
snap windowMenu
click 735 633 # Hide the pointer
click 735 659 # Show Mouse Clicks
click 715 547 # Microphone
drv move 550 400
snap target
click 550 400
sleep 1
snap during

drv placeWindow 65 100 560 396
sleep .4
click 155 220
drv move 620 510
snap movedClick
sleep .7
drv placeWindow 65 100 700 350
sleep 1
snap resized
[[ "$(kw /Effects org.kde.kwin.Effects.debug framecut busy)" == true ]]
drv placeWindow 320 202 560 396
sleep .6
# Cover the recorded window with a different Qt client.
build/pulse --clock > "$HOME/cover.log" 2>&1 &
cover=$!
sleep .8
state desktop 2
click 410 322 # A click on the covering client must not mark the source.
sleep .25
snap covered
key 1
wait_capture
snap preview
kill "$cover"
wait "$cover" || true
sleep .4
state desktop 1

overview
state KWin::OverviewEffect 1
drv move 500 420
shortcut 5
snap rememberedWindow
key 57 # Toggle to region and back without changing from recording to screenshot.
key 57
click 500 420
sleep 1.4
state KWin::OverviewEffect 1
overview
state desktop 1
sleep .6
click 862 220 # Close the source window. Finalize the MP4 automatically.
sleep .5
state desktop 0
wait_capture
snap onClose
visible
