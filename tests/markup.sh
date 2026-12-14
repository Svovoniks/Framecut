[[ "${FRAMECUT_TEST:-}" == isolated && "$HOME" == "$PWD/build/run-"* && "$XDG_RUNTIME_DIR" == /tmp/framecut-* ]] || exit 1
state desktop 1
shortcut 4
drag 360 295 820 575
sleep .7
cp "$HOME"/Pictures/Screenshots/Screenshot*.png "$HOME/original.png"
click 1140 746
sleep .85
state desktop 2
snap blank
# Six independent marks, including a real modal text entry.
key 2; drag 225 210 340 311
key 3; drag 425 280 552 190
key 4; drag 666 215 820 309
key 5; drag 220 450 412 515
key 6; drag 530 445 685 524
key 7; click 745 504
sleep .35
snap dialog
key 20; key 18; key 31; key 20; key 28
sleep .35
state desktop 2
snap allmarks
save_copy() {
    drv key 29 true; key 31; drv key 29 false
    sleep .35
    timeout 3 wl-paste --type image/png --no-newline > "$HOME/$1.png"
}
save_copy layer6
for i in {5..0}; do
    drv key 29 true; key 44; drv key 29 false
    save_copy "layer$i"
done
for i in {1..6}; do
    drv key 29 true; drv key 42 true; key 44; drv key 42 false; drv key 29 false
    save_copy "redo$i"
    cmp "$HOME/layer$i.png" "$HOME/redo$i.png"
done
cmp "$HOME"/Pictures/Screenshots/Screenshot*.png "$HOME/original.png"
snap saved
