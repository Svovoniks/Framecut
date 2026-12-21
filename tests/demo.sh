[[ "${FRAMECUT_TEST:-}" == isolated && "$HOME" == "$PWD/build/run-"* && "$XDG_RUNTIME_DIR" == /tmp/framecut-* ]] || exit 1
# Record the display pass in private KWin. The product recorder excludes the UI.
mkdir "$HOME/frames"
x=265; y=240
drv move "$x" "$y"
glide() {
    local from_x=$x from_y=$y i n=$3 t
    for ((i=1;i<=n;++i)); do
        t=$((i*i*(3*n-2*i)*10000/(n*n*n)))
        x=$((from_x+($1-from_x)*t/10000))
        y=$((from_y+($2-from_y)*t/10000))
        drv move "$x" "$y"
        sleep .027
    done
}
drv film true
sleep .35
overview
shortcut 4
sleep .55
drv button true
glide 915 660 28
state KWin::OverviewEffect 1
sleep .8
drv button false
sleep 1.1
shortcut 4
glide 585 395 12
key 57
sleep .75
click 585 395
sleep .85
shortcut 5
sleep .55
glide 813 728 13
sleep .65
glide 610 731 12
sleep .55
click 610 731
glide 706 731 7
click 706 731
glide 666 547 7
sleep .55
click 666 547
glide 811 728 8
sleep .75
glide 960 628 9
drv button true
glide 905 552 11
drv button false
sleep .55
key 1
visible
sleep .65
glide 1010 460 7
# Reopen the palette with the resized selection in place.
alias_key 5
hidden
sleep 1.3
key 1
visible
sleep .55
state KWin::OverviewEffect 1
drv film false
sleep .15
ffmpeg -v error -framerate 20 -i "$HOME/frames/%05d.png" -an -c:v libx264 -crf 15 -pix_fmt yuv420p -movflags +faststart -y build/overview-demo.mp4
