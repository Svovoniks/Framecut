[[ "${FRAMECUT_TEST:-}" == isolated && "$HOME" == "$PWD/build/run-"* && "$XDG_RUNTIME_DIR" == /tmp/framecut-* ]] || exit 1
state desktop 1
drv arrow | tee "$HOME/arrow.info"
drv move 810 727
visible
shortcut 5
hidden
snap alternate
drv move 810 63
snap topButton
key 1
visible
drv move 500 350
shortcut 5
snap desktop
drv move 813 728
snap desktopButton
key 1
overview
state KWin::OverviewEffect 1
drv move 1060 250
shortcut 5
snap start
for sample in "close 341" "screen 401" "window 442" "area 483" "record 536" "recordWindow 578" "video 619" "details 691" "capture 813"; do
   read -r name x <<< "$sample"
   drv move "$x" 728
   hidden
   snap "$name"
done
sleep .5
snap hint
click 611 728
snap chosen
click 706 731
drv move 684 657
hidden
snap popup
click 684 547
snap mic
drv move 826 730
snap run
drv move 240 160
snap resize
drv button true
drv move 318 278
snap resizing
drv button false
snap resized
key 1
state KWin::OverviewEffect 1
visible
snap restored
