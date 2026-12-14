[[ "${FRAMECUT_TEST:-}" == isolated && "$HOME" == "$PWD/build/run-"* && "$XDG_RUNTIME_DIR" == /tmp/framecut-* ]] || exit 1
# Operate Plasma's real Shortcuts module in this fixture's 1200x800 virtual
# desktop. Filter by name so installed applications don't affect row order.
open_settings() {
    kcmshell6 kcm_keys >"$HOME/kcm.log" 2>&1 &
    kcm=$!
    for _ in {1..50}; do
        if [[ "$(drv state)" == "desktop 2 "* ]]; then break; fi
        sleep .1
    done
    state desktop 2
    sleep .8
    click 445 166
    sleep .2
    for code in 33 19 30 50 18 46 22 20; do key "$code"; done # framecut
    sleep .55
    click 329 243
    sleep .35
}
close_settings() {
    click 704 715
    for _ in {1..50}; do
        if ! kill -0 "$kcm" 2>/dev/null; then break; fi
        sleep .1
    done
    ! kill -0 "$kcm" 2>/dev/null || return 1
    wait "$kcm"
    sleep .3
    state desktop 1
}
ctrl_alt() { drv key 29 true; drv key 56 true; key "$1"; drv key 56 false; drv key 29 false; }
component() { qdbus6 org.kde.kglobalaccel /component/framecut "org.kde.kglobalaccel.Component.$1"; }
check_custom() {
    [[ "$(component friendlyName)" = Framecut ]]
    [[ "$(component shortcutNames | sort)" = $'FramecutControls\nFramecutFullScreen\nFramecutRegion' ]]
    local file="$HOME/.config/kglobalshortcutsrc"
    grep -F 'FramecutFullScreen=none,' "$file"
    grep -F 'FramecutRegion=Ctrl+Alt+R,' "$file"
    grep -F 'FramecutControls=Alt+^,' "$file"
}
old_shortcuts_inactive() {
    for number in 3 4 5; do
        shortcut "$number"; visible
        alias_key "$number"; visible
    done
    sleep .2
    [[ "$(kw /Effects org.kde.kwin.Effects.debug framecut busy)" = false ]]
    if kw /Effects org.kde.kwin.Effects.activeEffects | grep -Fxq framecut; then return 1; fi
}
