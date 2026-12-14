[[ "${FRAMECUT_TEST:-}" == isolated && "$HOME" == "$PWD/build/run-"* && "$XDG_RUNTIME_DIR" == /tmp/framecut-* ]] || exit 1
kscreen-doctor output.Virtual-0.scale.1.25
sleep .5
kscreen-doctor -o | grep -E 'Scale|Geometry'
source tests/cursor.sh
