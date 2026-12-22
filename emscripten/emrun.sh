# Sourced by `run_test.sh` and `run_example.sh`, which serve their page with `emrun`.

# Process id of the last server. All build directories share it, as they share the port.
emrun_pid_file="${TMPDIR:-/tmp}/zancle-emrun-$UID.pid"

# Stop the server that an earlier run left behind, if it still exists. Other Python processes are not touched.
stop_previous_emrun() {
    local pid args
    pid=$(cat "$emrun_pid_file" 2>/dev/null) || return 0

    # The system may have given the id to another process since
    args=$(tr '\0' ' ' 2>/dev/null <"/proc/$pid/cmdline" || ps -p "$pid" -o args= 2>/dev/null)
    [[ "$args" == *emrun* ]] || return 0

    if [ -r "/proc/$pid/winpid" ]; then
        taskkill //F //PID "$(cat "/proc/$pid/winpid")" >/dev/null # `kill` would also end the browser
    else
        kill "$pid"
    fi

    # The port is free once the process is gone
    for _ in {1..20}; do
        kill -0 "$pid" 2>/dev/null || break
        sleep 0.1
    done
}

# Usage: run_emrun <emrun args...>
run_emrun() {
    stop_previous_emrun
    sh -c 'echo $$ >"$1"; shift; exec emrun "$@"' sh "$emrun_pid_file" "$@"
}
