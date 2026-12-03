#!/usr/bin/env bash
set -euo pipefail
script_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
project_dir=$(cd -- "$script_dir/.." && pwd)
cd "$project_dir"
if [[ ${EUID:-$(id -u)} -eq 0 ]]; then
    echo "Do not run the AutoTranslate application as root. Use your regular user account." >&2
    exit 1
fi

if [[ ${1:-} == --built ]]; then
    shift
else
    "$script_dir/install_dependencies.sh"
    make --no-print-directory all
fi
if [[ -n ${AUTOTRANSLATE_API_URL:-} ]]; then
    exec "$script_dir/start_translation.sh" -- "$project_dir/build/autotranslate" "$@"
fi
"$script_dir/setup_python.sh"
exec "$script_dir/start_translation.sh" -- "$project_dir/build/autotranslate" "$@"
