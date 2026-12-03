#!/usr/bin/env bash
set -euo pipefail

mode=all
for arg in "$@"; do
    case "$arg" in
        --check-only) mode=check ;;
        --build-only) mode=build ;;
        --help|-h) echo "Usage: $0 [--check-only|--build-only]"; exit 0 ;;
        *) echo "Unknown option: $arg" >&2; exit 2 ;;
    esac
done

script_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
project_dir=$(cd -- "$script_dir/.." && pwd)

if [[ ! -r /etc/os-release ]]; then
    echo "Cannot identify this Linux distribution: /etc/os-release is missing." >&2
    exit 1
fi
# shellcheck disable=SC1091
. /etc/os-release
system_packages=()
build_packages=()
python_packages=()
missing_commands=()
missing_modules=()

case "${ID:-}" in
    arch|manjaro|endeavouros)
        build_packages=(base-devel pkgconf gtk4 glib2 json-glib curl util-linux procps-ng)
        python_packages=(python python-pip)
        ;;
    ubuntu|debian)
        build_packages=(build-essential pkg-config libgtk-4-dev libglib2.0-dev libcurl4-openssl-dev libjson-glib-dev util-linux procps)
        python_packages=(python3 python3-venv python3-pip)
        ;;
    *)
        echo "Unsupported distribution '${ID:-unknown}'. Supported: Arch Linux, Ubuntu and Debian." >&2
        exit 1
        ;;
esac
if [[ $mode == all ]] && ! command -v uv >/dev/null 2>&1; then
    found_supported_python=false
    for candidate in python3 python3.13 python3.12 python3.11 python3.10 python3.9 python3.8; do
        if command -v "$candidate" >/dev/null 2>&1 &&
           "$candidate" -c 'import sys,venv; raise SystemExit(not (3,8) <= sys.version_info[:2] < (3,14))' >/dev/null 2>&1; then
            found_supported_python=true
            break
        fi
    done
    if [[ $found_supported_python != true ]]; then
        case "${ID:-}" in
            arch|manjaro|endeavouros) python_packages+=(uv) ;;
            ubuntu|debian)
                if command -v apt-cache >/dev/null 2>&1 && apt-cache show uv >/dev/null 2>&1; then python_packages+=(uv); fi
                ;;
        esac
    fi
fi
system_packages=("${build_packages[@]}")
if [[ $mode == all ]]; then system_packages+=("${python_packages[@]}"); fi

for command_name in gcc make pkg-config; do
    if ! command -v "$command_name" >/dev/null 2>&1; then missing_commands+=("$command_name"); fi
done
for module in gtk4 glib-2.0 libcurl json-glib-1.0; do
    if ! pkg-config --exists "$module" 2>/dev/null; then missing_modules+=("$module"); fi
done
if [[ $mode == all ]]; then
    python_ok=false
    for python_command in python3 python3.13 python3.12 python3.11 python3.10 python3.9 python3.8; do
        if command -v "$python_command" >/dev/null 2>&1 &&
           "$python_command" -c 'import sys,venv; raise SystemExit(not (3,8) <= sys.version_info[:2] < (3,14))' >/dev/null 2>&1; then
            python_ok=true
            break
        fi
    done
    if [[ $python_ok != true ]] && command -v uv >/dev/null 2>&1; then python_ok=true; fi
    if [[ $python_ok != true ]]; then missing_commands+=("Python 3.8–3.13 with venv support (or uv for managed Python 3.13)"); fi
    if ! command -v flock >/dev/null 2>&1; then missing_commands+=(flock); fi
fi

if ((${#missing_commands[@]} == 0 && ${#missing_modules[@]} == 0)); then
    echo "Required dependencies are available."
    exit 0
fi

echo "Missing dependencies:"
for item in "${missing_commands[@]}" "${missing_modules[@]}"; do [[ -n $item ]] && printf '  - %s\n' "$item"; done
printf 'Package candidates: %s\n' "${system_packages[*]}"
if [[ $mode == check ]]; then
    echo "Check-only mode does not install packages." >&2
    exit 1
fi
if [[ ${CI:-} == true || ${CI:-} == 1 || ! -t 0 ]]; then
    echo "Automatic installation is disabled in non-interactive mode. Install the packages listed below, then rerun." >&2
    printf 'Packages: %s\n' "${system_packages[*]}" >&2
    exit 1
fi

printf 'Install the missing system packages with the system package manager? [y/N] '
IFS= read -r answer
case "$answer" in y|Y|yes|YES) ;; *) echo "Installation cancelled." >&2; exit 1 ;; esac

if [[ ${EUID:-$(id -u)} -eq 0 ]]; then
    sudo_cmd=()
else
    if ! command -v sudo >/dev/null 2>&1; then
        echo "sudo is required to install system packages. No changes were made." >&2
        exit 1
    fi
    sudo_cmd=(sudo)
fi
case "${ID:-}" in
    arch|manjaro|endeavouros)
        "${sudo_cmd[@]}" pacman -S --needed --noconfirm "${system_packages[@]}"
        ;;
    ubuntu|debian)
        "${sudo_cmd[@]}" apt-get update
        "${sudo_cmd[@]}" apt-get install -y --no-install-recommends "${system_packages[@]}"
        ;;
esac

if [[ $mode == all ]]; then
    python_ok=false
    for python_command in python3 python3.13 python3.12 python3.11 python3.10 python3.9 python3.8; do
        if command -v "$python_command" >/dev/null 2>&1 &&
           "$python_command" -c 'import sys,venv; raise SystemExit(not (3,8) <= sys.version_info[:2] < (3,14))' >/dev/null 2>&1; then python_ok=true; break; fi
    done
    if [[ $python_ok != true ]] && command -v uv >/dev/null 2>&1; then
        mkdir -p "$project_dir/.runtime/uv-python" "$project_dir/.runtime/uv-cache"
        UV_PYTHON_INSTALL_DIR="$project_dir/.runtime/uv-python" \
            UV_CACHE_DIR="$project_dir/.runtime/uv-cache" uv python install 3.13 --no-bin
        python_ok=true
    fi
    if [[ $python_ok != true ]]; then
        echo "No supported Python interpreter (3.8–3.13) with venv support was found." >&2
        echo "Install uv (then rerun) to use its isolated Python 3.13 runtime." >&2
        exit 1
    fi
fi
echo "System dependencies are ready."
