# Setup and development

## Quick Start

```bash
git clone REPOSITORY_URL
cd Projet_C
make
make test
make run
```

You can run `make run` directly from a clone. It checks dependencies, builds the GTK application, prepares the Python service and starts LibreTranslate for the lifetime of the app.

## What setup does

- Supports Arch Linux, Ubuntu and Debian.
- Uses the distribution package manager for missing system dependencies. It displays the package list and asks before using sudo. It never performs a full system upgrade.
- Creates a project-local `.venv` and installs the pinned LibreTranslate dependency set without modifying system Python packages.
- Uses Python 3.8–3.13 when available. On a recent Arch system with only Python 3.14, it uses uv's project-local Python 3.13 runtime under `.runtime/uv-python/`.
- Downloads only LibreTranslate/Argos models needed for `fr`, `en` and `vi`, into `.runtime/models/`.
- Binds the service only to `127.0.0.1`; selects an available local port if port 5000 is occupied.
- Keeps logs and temporary setup state in ignored `.runtime/`.

The first setup requires Internet access for the Python packages and models. Subsequent runs reuse the environment and cache and can run offline. Direct translation models are used where available; LibreTranslate can pivot through English when a direct pair is missing.

The C application itself stays C11 with GTK4 and GLib. Python is only for LibreTranslate and setup automation. Docker is not required.

In the editor, sentences ending with `.`, `?`, `!`, `...` or `…` are translated automatically after a short edit-coalescing delay. Rapid punctuation bursts are treated as one ending. Common decimals, abbreviations, initials, URLs and email addresses are handled by lightweight parser heuristics; ambiguous cases may still need manual translation. Text without a recognized final mark remains as written until completed; the **Traduire** button is available for a manual whole-document request. The original text remains untouched, and source-language selection is manual.

## Commands

| Command | Purpose |
|---|---|
| `make` | Check native build dependencies and compile the GTK app. |
| `make test` | Run deterministic tests; no models, server, Docker or internet needed. |
| `make test-sanitize` | Run the same unit/UI suite with AddressSanitizer and UndefinedBehaviorSanitizer (leak detection disabled for GTK process-wide allocations). |
| `make run` | Prepare the local service, launch the app, and clean up its server process on exit. |
| `make setup` | Prepare system/Python dependencies and download and verify all six language directions. |
| `make test-integration` | Run six real translations using the managed local service or configured external endpoint. |
| `make doctor` | Check system requirements and report setup/cache state. |
| `make clean` | Remove build outputs only. History, models and installed dependencies remain. |

## Configuration

The history directory is configured in `etc/config.ini`:

```ini
[fichiers]
historique=data/
```

The directory is relative to the application's working directory and is created when the app starts. `history.bin` stores original and translated UTF-8 text with the language labels; `history.txt` is its readable export. Generated histories are ignored by Git. To keep an existing history, set `historique` to its directory; AutoTranslate does not migrate or remove old history files.

The local service uses `127.0.0.1` and port 5000 by default. If that port is in use, AutoTranslate selects another free loopback port and sets `AUTOTRANSLATE_API_URL` only for the application process. To choose a preferred local port:

```bash
env AUTOTRANSLATE_LOCAL_PORT=5050 make run
```

For an advanced external LibreTranslate instance, configure the endpoint in your shell. Remote endpoints must use HTTPS; local HTTP is accepted by the client:

```bash
env AUTOTRANSLATE_API_URL="https://translation.example" AUTOTRANSLATE_API_KEY="your-key" make run
```

Omit `AUTOTRANSLATE_API_KEY` when the endpoint does not require one.

The external service must support `fr`, `en` and `vi`. Keep credentials out of the repository and shell history where possible.

## Troubleshooting

- **System packages are missing:** rerun `make run` in an interactive terminal and approve the displayed package installation. CI can use `scripts/install_dependencies.sh --check-only` to check without prompting.
- **Initial setup cannot reach the internet:** check your network, then rerun `make run`. Partial Python/model downloads are not marked complete and can be retried.
- **Python version is unsupported:** install `uv` using your distribution package manager, then rerun. Arch setup includes uv when the system Python is newer than supported; Ubuntu/Debian versions that provide uv install it automatically when needed. The setup script uses a project-local Python 3.13 runtime when no supported system interpreter exists.
- **A language direction fails:** run `make test-integration` and inspect `.runtime/logs/libretranslate.log`. First-time model setup needs network access; after successful setup the cache is local.
- **Port is occupied:** the launcher normally selects a free port. To choose one explicitly, set `AUTOTRANSLATE_LOCAL_PORT` to a free port.
- **Service already in use:** close the other AutoTranslate window launched from the same checkout. The launcher serializes managed service lifetimes and never kills unrelated processes.
- **GTK is unavailable:** ensure a graphical desktop session is active, then run `make run` from that session.

`make test` uses local simulated HTTP and GTK operations. It does not claim that a real translation provider works; use `make test-integration` for that check.

For a reproducible oral demonstration, follow [docs/DEMO.md](docs/DEMO.md).
