#!/usr/bin/env bash
set -euo pipefail
script_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
project_dir=$(cd -- "$script_dir/.." && pwd)
cd "$project_dir"

mode=run
if [[ ${1:-} == --prepare ]]; then mode=prepare; shift; fi
if [[ ${1:-} == -- ]]; then shift; fi
if [[ $mode == run && $# -eq 0 ]]; then
    echo "Usage: $0 [--prepare | -- application [args...]]" >&2
    exit 2
fi
if [[ $mode == run && ${EUID:-$(id -u)} -eq 0 ]]; then
    echo "Do not run the AutoTranslate application as root. Use your regular user account." >&2
    exit 1
fi

if [[ -n ${AUTOTRANSLATE_API_URL:-} ]]; then
    if [[ $mode == prepare ]]; then
        python3 - "$AUTOTRANSLATE_API_URL" <<'PY'
import json, os, sys, urllib.request
base = sys.argv[1].rstrip("/")
api_key = os.environ.get("AUTOTRANSLATE_API_KEY")
cases = [("fr", "en", "Bonjour, comment allez-vous ?"),
         ("en", "fr", "Hello, how are you?"),
         ("en", "vi", "Hello, how are you?"),
         ("vi", "en", "Xin chào, bạn khỏe không?"),
         ("fr", "vi", "Bonjour, comment allez-vous ?"),
         ("vi", "fr", "Xin chào, bạn khỏe không?")]
for source, target, text in cases:
    payload = {"q": text, "source": source, "target": target, "format": "text"}
    if api_key: payload["api_key"] = api_key
    body = json.dumps(payload).encode()
    request = urllib.request.Request(base + "/translate", data=body,
        headers={"Content-Type": "application/json"})
    with urllib.request.urlopen(request, timeout=45) as response:
        result = json.load(response).get("translatedText", "")
    if not isinstance(result, str) or not result.strip():
        raise SystemExit(f"Empty translation for {source}->{target}")
    print(f"{source}->{target}: {result}")
PY
        exit 0
    fi
    exec "$@"
fi

if [[ ! -x .venv/bin/libretranslate ]]; then
    "$script_dir/setup_python.sh"
fi
mkdir -p .runtime/logs .runtime/data .runtime/cache
export ARGOS_PACKAGES_DIR="$project_dir/.runtime/models"
export ARGOS_DEVICE_TYPE=cpu
export LT_LOAD_ONLY=en,fr,vi
export LT_UPDATE_MODELS=false
export LT_DISABLE_WEB_UI=true
export LT_THREADS=${LT_THREADS:-1}
export XDG_DATA_HOME="$project_dir/.runtime/data"
export XDG_CACHE_HOME="$project_dir/.runtime/cache"

# Serialize the lifetime of the managed server; a second app cannot stop or
# interfere with a service owned by another run of this checkout.
exec 8>.runtime/service.lock
if ! flock -n 8; then
    echo "AutoTranslate's managed service is already in use by another launch." >&2
    echo "Close the other app window and retry." >&2
    exit 1
fi

requested_port=${AUTOTRANSLATE_LOCAL_PORT:-5000}
if [[ ! $requested_port =~ ^[0-9]+$ ]] || ((requested_port < 1 || requested_port > 65535)); then
    echo "AUTOTRANSLATE_LOCAL_PORT must be between 1 and 65535." >&2
    exit 1
fi
port=$requested_port
if ! .venv/bin/python - "$port" <<'PY'
import socket, sys
s = socket.socket()
try:
    s.bind(("127.0.0.1", int(sys.argv[1])))
except OSError:
    raise SystemExit(1)
finally:
    s.close()
PY
then
    port=$(.venv/bin/python - <<'PY'
import socket
s = socket.socket()
s.bind(("127.0.0.1", 0))
print(s.getsockname()[1])
s.close()
PY
)
    echo "Port $requested_port is occupied; using 127.0.0.1:$port for this launch."
fi
export AUTOTRANSLATE_API_URL="http://127.0.0.1:$port"
log_file="$project_dir/.runtime/logs/libretranslate.log"
"$project_dir/.venv/bin/libretranslate" --host 127.0.0.1 --port "$port" --load-only en,fr,vi >>"$log_file" 2>&1 &
server_pid=$!

cleanup() {
    status=$?
    trap - EXIT INT TERM HUP
    if [[ -n ${server_pid:-} ]] && kill -0 "$server_pid" 2>/dev/null; then
        kill -TERM "$server_pid" 2>/dev/null || true
        for _ in {1..50}; do
            state=$(ps -o stat= -p "$server_pid" 2>/dev/null | tr -d ' ' || true)
            [[ -z $state || $state == Z* ]] && break
            sleep 0.1
        done
        state=$(ps -o stat= -p "$server_pid" 2>/dev/null | tr -d ' ' || true)
        if [[ -n $state && $state != Z* ]]; then kill -KILL "$server_pid" 2>/dev/null || true; fi
        wait "$server_pid" 2>/dev/null || true
    fi
    exit "$status"
}
trap cleanup EXIT INT TERM HUP
trap 'exit 130' INT
trap 'exit 143' TERM HUP

health_check() {
    .venv/bin/python - "$AUTOTRANSLATE_API_URL" "$1" <<'PY'
import json, os, sys, urllib.error, urllib.request
base, action = sys.argv[1:]
try:
    if action == "languages":
        req = urllib.request.Request(base + "/languages", method="GET")
        with urllib.request.urlopen(req, timeout=3) as r:
            data = json.load(r)
        codes = {entry.get("code") for entry in data}
        if not {"en", "fr", "vi"}.issubset(codes): raise SystemExit(2)
    else:
        pairs = [("fr", "en", "Bonjour, comment allez-vous ?"),
                 ("en", "fr", "Hello, how are you?"),
                 ("en", "vi", "Hello, how are you?"),
                 ("vi", "en", "Xin chào, bạn khỏe không?"),
                 ("fr", "vi", "Bonjour, comment allez-vous ?"),
                 ("vi", "fr", "Xin chào, bạn khỏe không?")]
        for source, target, text in pairs:
            payload = {"q": text, "source": source, "target": target, "format": "text"}
            api_key = os.environ.get("AUTOTRANSLATE_API_KEY")
            if api_key: payload["api_key"] = api_key
            body = json.dumps(payload).encode()
            req = urllib.request.Request(base + "/translate", data=body,
                 headers={"Content-Type": "application/json"})
            with urllib.request.urlopen(req, timeout=45) as r:
                result = json.load(r).get("translatedText", "")
            if not isinstance(result, str) or not result.strip():
                raise SystemExit(f"Empty translation for {source}->{target}")
            print(f"{source}->{target}: {result}")
except Exception as exc:
    print(exc, file=sys.stderr)
    raise SystemExit(1)
PY
}

ready=false
timeout_seconds=${AUTOTRANSLATE_STARTUP_TIMEOUT:-900}
for ((second=0; second<timeout_seconds; second++)); do
    if ! kill -0 "$server_pid" 2>/dev/null; then
        echo "LibreTranslate exited during startup. Recent log output:" >&2
        tail -n 60 "$log_file" >&2 || true
        exit 1
    fi
    if health_check languages >/dev/null 2>&1; then ready=true; break; fi
    sleep 1
done
if [[ $ready != true ]]; then
    echo "LibreTranslate did not become ready within ${timeout_seconds}s. Recent log output:" >&2
    tail -n 60 "$log_file" >&2 || true
    exit 1
fi
if [[ ! -f .runtime/models.verified || $mode == prepare ]]; then
    echo "Checking real translations for fr, en and vi; initial model downloads may take several minutes."
    if ! health_check translations; then
        echo "One or more required language directions failed. Check Internet access and .runtime/logs/libretranslate.log." >&2
        exit 1
    fi
    touch .runtime/models.verified
else
    # The first-run smoke test records success. Confirm its four Argos packages
    # remain present, but avoid running six translations on every app launch.
    models_present=true
    shopt -s nullglob
    for pair in fr_en en_fr en_vi vi_en; do
        model_files=("$ARGOS_PACKAGES_DIR/translate-${pair}-"*/model/model.bin)
        if ((${#model_files[@]} == 0)) || [[ ! -s ${model_files[0]} ]]; then
            models_present=false
            break
        fi
    done
    shopt -u nullglob
    if [[ $models_present != true ]]; then
        echo "The verified Argos model cache is incomplete. Run 'make setup' with Internet access." >&2
        exit 1
    fi
fi
echo "LibreTranslate ready at $AUTOTRANSLATE_API_URL (logs: $log_file)."
if [[ $mode == prepare ]]; then exit 0; fi
"$@"
