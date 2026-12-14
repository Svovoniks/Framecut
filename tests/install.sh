[[ "${FRAMECUT_TEST:-}" == isolated && "$HOME" == "$PWD/build/run-"* && "$XDG_RUNTIME_DIR" == /tmp/framecut-* ]] || exit 1
# The installed plugin was discovered from the private plugin directory on startup.
loaded | grep -qx framecut
desktop="$HOME/.local/share/applications/org.framecut.Capture.desktop"
icon="$HOME/.local/share/icons/hicolor/scalable/apps/org.framecut.Capture.svg"
cp "$desktop" "$HOME/branded.desktop"
cmp "$icon" assets/org.framecut.Capture.svg
[[ "$(kiconfinder6 org.framecut.Capture)" = "$icon" ]]
grep -Fxq 'Icon=org.framecut.Capture' "$desktop"
./setup blue-icon
cmp "$icon" assets/framecut-blue.svg
./setup icon
cmp "$icon" assets/org.framecut.Capture.svg
cmp "$desktop" "$HOME/branded.desktop"
./setup restore-icon
grep -Fxq 'Icon=camera-photo' "$desktop"
[[ ! -e "$icon" ]]
ln -s "$HOME/branded.desktop" "$icon"
if ./setup icon; then echo "Replaced a symlink" >&2; exit 1; fi
[[ -L "$icon" ]]
rm "$icon"
./setup icon
./setup icon
cmp "$desktop" "$HOME/branded.desktop"
cmp "$icon" assets/org.framecut.Capture.svg
mkdir -p "$HOME/.config/keyd"
printf '[*]\nalt+shift.4 = M-S-f12\nalt+shift.3 = S-print\nalt.f = C-f\n' > "$HOME/.config/keyd/app.conf"
cp "$HOME/.config/keyd/app.conf" "$HOME/original"
./setup keys
for n in 3 4 5; do grep -Fxq "alt+shift.$n = A-S-$n" "$HOME/.config/keyd/app.conf"; done
./setup restore-keys
cmp "$HOME/.config/keyd/app.conf" "$HOME/original"
./setup keys
desktop-file-validate "$HOME/.local/share/applications/org.framecut.Capture.desktop"
overview
wait_state KWin::OverviewEffect 1
alias_key 4
drv move 180 145
drv button true
drv move 500 385
drv button false
sleep .7
wait_capture
alias_key 3
sleep .7
wait_capture
alias_key 5
snap alias-panel
key 1
sleep .3
state KWin::OverviewEffect 1
./setup remove
cmp "$HOME/.config/keyd/app.conf" "$HOME/original"
[[ ! -e "$HOME/.local/lib/framecut" && ! -e "$desktop" && ! -e "$icon" ]]
if loaded | grep -qx framecut; then exit 1; fi
sleep .9
if grep -q '^\[framecut\]' "$HOME/.config/kglobalshortcutsrc"; then exit 1; fi
state KWin::OverviewEffect 1
