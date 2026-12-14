[[ "${FRAMECUT_TEST:-}" == isolated && "$HOME" == "$PWD/build/run-"* && "$XDG_RUNTIME_DIR" == /tmp/framecut-* ]] || exit 1
[[ "$(kw /Effects org.kde.kwin.Effects.debug framecut version)" = "$release" ]]
[[ -L "$HOME/.local/lib/framecut/plugins/kwin/effects/plugins/framecut.so" ]]
source tests/probe.sh
alias_key 5
drv move 813 728
hidden
snap startup
key 1
visible
state KWin::OverviewEffect 1
