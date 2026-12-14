[[ "${FRAMECUT_TEST:-}" == isolated && "$HOME" == "$PWD/build/run-"* && "$XDG_RUNTIME_DIR" == /tmp/framecut-* ]] || exit 1
pipewire >"$HOME/pipewire.log" 2>&1 &
pw_pid=$!
sleep .25
wireplumber -p policy >"$HOME/wp.log" 2>&1 &
wp_pid=$!
pipewire-pulse >"$HOME/pulse-server.log" 2>&1 &
pa_pid=$!
sleep .55
pactl load-module module-null-sink sink_name=fixture
pactl set-default-sink fixture
pactl set-default-source fixture.monitor
ffmpeg -nostdin -hide_banner -loglevel error -re -f lavfi -i sine=frequency=623:sample_rate=48000 -f pulse 'Test tone' >"$HOME/tone.log" 2>&1 &
tone_pid=$!
