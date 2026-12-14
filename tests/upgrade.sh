[[ "${FRAMECUT_TEST:-}" == isolated && "$HOME" == "$PWD/build/run-"* && "$XDG_RUNTIME_DIR" == /tmp/framecut-* ]] || exit 1
root="$HOME/.local/lib/framecut"
plugin="$root/plugins/kwin/effects/plugins/framecut.so"
version() { kw /Effects org.kde.kwin.Effects.debug framecut version; }
pid() { qdbus6 org.freedesktop.DBus /org/freedesktop/DBus org.freedesktop.DBus.GetConnectionUnixProcessID org.kde.KWin; }
old=$(version)
original=$(pid)
echo "Initial version ${old:-original}"
# Older installations used the stock camera icon.
./setup restore-icon
desktop="$HOME/.local/share/applications/org.framecut.Capture.desktop"
grep -Fxq 'Icon=camera-photo' "$desktop"
mkdir -p "$HOME/.config/keyd"
printf '[*]\nalt+shift.4 = M-S-f12\nalt+shift.3 = S-print\nalt.f = C-f\n' > "$HOME/.config/keyd/app.conf"
cp "$HOME/.config/keyd/app.conf" "$HOME/original-keys"
# Seed exactly the aliases installed by the 2.1 installer, even in a source
# archive test using the synthetic previous plugin.
cp "$HOME/original-keys" "$root/keyd-before.conf"
printf '[*]\nalt+shift.4 = M-S-f10\nalt+shift.3 = M-S-f9\nalt+shift.5 = M-S-f11\nalt.f = C-f\n' > "$HOME/.config/keyd/app.conf"
cp "$HOME/.config/keyd/app.conf" "$HOME/active-keys"
printf '[*]\nalt+shift.4 = A-S-4\nalt+shift.3 = A-S-3\nalt+shift.5 = A-S-5\nalt.f = C-f\n' > "$HOME/native-keys"
cp "$plugin" "$HOME/before-plugin"
cp "$root/framecut" "$HOME/before-helper"
icon="$HOME/.local/share/icons/hicolor/scalable/apps/org.framecut.Capture.svg"
printf 'custom artwork\n' > "$icon"
if ./setup update; then echo "Replaced custom artwork" >&2; exit 1; fi
grep -Fxq 'custom artwork' "$icon"
grep -Fxq 'Icon=camera-photo' "$desktop"
cmp "$HOME/before-plugin" "$plugin"
cmp "$HOME/before-helper" "$root/framecut"
cmp "$HOME/active-keys" "$HOME/.config/keyd/app.conf"
rm "$icon"
shortcut 5
snap old
if ./setup update; then echo "Unsafe active update" >&2; exit 1; fi
cmp "$HOME/active-keys" "$HOME/.config/keyd/app.conf"
key 1
visible
./setup update
[[ "$(version)" == "$release" && $(pid) == "$original" && -L "$plugin" ]]
cmp build/kwin/effects/plugins/framecut.so "$plugin"
cmp build/framecut "$root/framecut"
grep -Fxq 'Icon=org.framecut.Capture' "$desktop"
cmp "$(kiconfinder6 org.framecut.Capture)" assets/org.framecut.Capture.svg
cmp "$HOME/native-keys" "$HOME/.config/keyd/app.conf"
./setup blue-icon
cmp "$icon" assets/framecut-blue.svg
./setup update
cmp "$icon" assets/org.framecut.Capture.svg
alias_key 5
drv move 813 728
hidden
snap updated
key 1
visible
overview
state KWin::OverviewEffect 1
./setup rollback
[[ "$(version)" == "$old" && $(pid) == "$original" ]]
cmp "$HOME/before-plugin" "$plugin"
cmp "$HOME/before-helper" "$root/framecut"
if [[ "$old" != fixture ]]; then
    cmp "$HOME/active-keys" "$HOME/.config/keyd/app.conf"
    [[ "$(qdbus6 org.kde.kglobalaccel /component/framecut org.kde.kglobalaccel.Component.isActive)" = false ]]
fi
alias_key 4
hidden
key 1
visible
./setup update
[[ "$(version)" == "$release" && $(pid) == "$original" ]]
cmp "$HOME/native-keys" "$HOME/.config/keyd/app.conf"
cmp "$HOME/original-keys" "$root/keyd-before.conf"
drv move 510 488
alias_key 5
drv move 813 728
hidden
snap afterRollback
click 813 728
sleep .8
visible
timeout 3 wl-paste --type image/png --no-newline > "$HOME/after.png"
cmp "$HOME"/Pictures/Screenshots/Screenshot*.png "$HOME/after.png"
right_click 1137 747
state KWin::OverviewEffect 1
test -s "$HOME/.local/state/framecut/selection.ini"
./setup remove
test ! -e "$HOME/.local/state/framecut/selection.ini"
cmp "$HOME/original-keys" "$HOME/.config/keyd/app.conf"
[[ ! -e "$root" && $(pid) == "$original" ]]
state KWin::OverviewEffect 1
sleep .9
if grep -q '^\[framecut\]' "$HOME/.config/kglobalshortcutsrc"; then exit 1; fi
