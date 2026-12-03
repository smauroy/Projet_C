#!/usr/bin/env bash
set -euo pipefail
script_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
project_dir=$(cd -- "$script_dir/.." && pwd)
cd "$project_dir"

"$script_dir/install_dependencies.sh"
mkdir -p .runtime/venvs .runtime/uv-cache
exec 9>.runtime/setup.lock
flock 9

requirements_hash=$(sha256sum requirements.txt | cut -d' ' -f1)
python_command=
python_version=
for candidate in python3.13 python3.12 python3.11 python3.10 python3.9 python3.8 python3; do
    if command -v "$candidate" >/dev/null 2>&1; then
        version=$($candidate -c 'import sys; print("%d.%d" % sys.version_info[:2])' 2>/dev/null || true)
        if [[ $version =~ ^3\.(8|9|10|11|12|13)$ ]] && "$candidate" -c 'import venv' >/dev/null 2>&1; then
            python_command=$(command -v "$candidate")
            python_version=$version
            break
        fi
    fi
done

if [[ -z $python_command ]]; then
    if ! command -v uv >/dev/null 2>&1; then
        echo "Python 3.8–3.13 is required. Install uv or a supported system Python." >&2
        exit 1
    fi
    mkdir -p "$project_dir/.runtime/uv-python"
    UV_PYTHON_INSTALL_DIR="$project_dir/.runtime/uv-python" \
        UV_CACHE_DIR="$project_dir/.runtime/uv-cache" uv python install 3.13 --no-bin
    python_command=$(UV_PYTHON_INSTALL_DIR="$project_dir/.runtime/uv-python" \
        UV_CACHE_DIR="$project_dir/.runtime/uv-cache" uv python find --no-project --managed-python 3.13)
    python_version=3.13
fi

python_identity=$(readlink -f -- "$python_command" | sha256sum | cut -c1-12)
env_key="py${python_version}-${python_identity}-${requirements_hash}"
env_dir="$project_dir/.runtime/venvs/$env_key"
ready_file="$env_dir/.setup-complete"
venv_python="$env_dir/bin/python"
if [[ ! -f $ready_file ]] || ! "$venv_python" -c 'import libretranslate' >/dev/null 2>&1; then
    rm -rf -- "$env_dir"
    "$python_command" -m venv "$env_dir"
    "$env_dir/bin/pip" install --disable-pip-version-check --requirement "$project_dir/requirements.txt"
    "$venv_python" -c 'import libretranslate, argostranslate'
    touch "$ready_file"
fi

link_tmp="$project_dir/.venv.next.$$"
rm -f -- "$link_tmp"
ln -s ".runtime/venvs/$env_key" "$link_tmp"
mv -Tf -- "$link_tmp" "$project_dir/.venv"
echo "Python environment ready: .venv (Python $python_version, requirements $requirements_hash)."
