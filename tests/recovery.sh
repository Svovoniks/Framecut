[[ "${FRAMECUT_TEST:-}" == isolated && "$HOME" == "$PWD/build/run-"* && "$XDG_RUNTIME_DIR" == /tmp/framecut-* ]] || exit 1
root="$HOME/.local/lib/framecut"
active() { kw /Effects org.kde.kwin.Effects.activeEffects | grep -qx framecut; }
state desktop 1
drv move 300 400
shortcut 5
click 611 734
click 708 734
hidden
# An output bounds change cancels both the chooser and the menu.
kscreen-doctor output.Virtual-0.scale.1.25
sleep .5
visible
if active; then exit 1; fi
kscreen-doctor output.Virtual-0.scale.1
sleep .5
visible
overview
state KWin::OverviewEffect 1
mv "$root/framecut" "$root/disabled"
shortcut 4
drag 300 310 605 528
sleep .4
visible
active
snap noHelper
mv "$root/disabled" "$root/framecut"
right_click 1130 748
visible
if active; then exit 1; fi
# A failed clipboard must not lose the saved file.
shortcut 4
drag 330 242 774 516
sleep .7
snap savedOnly
test -s "$(find "$HOME/Pictures" -name 'Screenshot*.png' -print -quit)"
if timeout 1 wl-paste --type image/png --no-newline > "$HOME/empty-clipboard.png" 2>/dev/null; then exit 1; fi
rm "$HOME/disabled-clipboard/wl-copy"
drv move 1140 746
hidden
snap beforeTimeout
sleep 6.5
active
hidden
snap heldPreview
drv move 600 400
visible
for i in {1..40}; do if ! active; then break; fi; sleep .2; done
if active; then exit 1; fi
visible
state KWin::OverviewEffect 1
snap expired
shortcut 4
drag 330 242 774 516
sleep .7
snap copied
timeout 3 wl-paste --type image/png --no-newline > "$HOME/recovered.png"
state KWin::OverviewEffect 1
