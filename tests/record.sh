[[ "${FRAMECUT_TEST:-}" == isolated && "$HOME" == "$PWD/build/run-"* && "$XDG_RUNTIME_DIR" == /tmp/framecut-* ]] || exit 1
overview
shortcut 5
click 564 731
snap fullselect
click 817 734
sleep 2
snap fullrec
drv move 1120 40
hidden
snap stopHover
click 1120 40
sleep 1.7
state KWin::OverviewEffect 1
ffmpeg -v error -ss 0.65 -i "$HOME"/Videos/Recordings/*.mp4 -frames:v 1 "$HOME/check.png"
overview
state desktop 1
shortcut 5
click 612 734
click 704 734
click 682 628 # Microphone uses the virtual source in this private session.
drv move 240 160
drv button true
drv move 300 250
drv button false
snap resized
key 28
sleep 2
key 1
sleep 1.5
state desktop 1
drv move 520 380
alias_key 5
snap afterVideo
key 1
visible
