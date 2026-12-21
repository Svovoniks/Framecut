[[ "${FRAMECUT_TEST:-}" == isolated && "$HOME" == "$PWD/build/run-"* && "$XDG_RUNTIME_DIR" == /tmp/framecut-* ]] || exit 1
overview
shortcut 5
click 536 731
snap fullselect
click 817 734
sleep 2
snap fullrec
check_badge() {
    drv move 1120 40
    hidden
    snap stopHover
    drag 1120 40 160 92
    drv move 430 470
    snap movedBadge
    snap partialBadge 67 86
    [[ "$(kw /Effects org.kde.kwin.Effects.debug framecut busy)" = true ]]
    click 160 92
}
read -r arch kwin < build/kwin/effects/plugins/target
if [[ "$kwin" == 6.3.* ]]; then
    # One monitor and no space outside the recorded area.
    drv move 1120 40
    visible
    key 1
else
    check_badge
fi
wait_capture
snap recordingPreview
snap partialPreview 1160 658
drv move 1110 749
hidden
sleep 6.5
snap folderHover
click 1110 749
visible
movies=("$HOME"/Videos/Recordings/*.mp4)
[[ "$(drv revealed)" == "${movies[0]}" ]]
state KWin::OverviewEffect 1
ffmpeg -v error -ss 0.65 -i "$HOME"/Videos/Recordings/*.mp4 -frames:v 1 "$HOME/check.png"
overview
state desktop 1
shortcut 5
snap rememberedDisplay
click 612 734
click 704 734
click 682 547 # Microphone uses the virtual source in this private session.
drv move 240 160
drv button true
drv move 300 250
drv button false
snap resized
key 28
sleep 2
if [[ "$kwin" == 6.3.* ]]; then
    check_badge
else
    key 1
fi
sleep 1.5
state desktop 1
drv move 520 380
alias_key 5
snap afterVideo
key 30
snap defaultAudio
key 1
key 1
visible
