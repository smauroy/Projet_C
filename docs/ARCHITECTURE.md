# AutoTranslate architecture

## Native application

`src/main.c` starts `GtkApplication`; `src/ui/editor.c` builds the GTK4 editor. The sentence parser in `src/core/sentence_parser.c` uses GLib and does not depend on GTK. Successful translations are added to history through `src/storage/save.c`.

The application and UI are written in C11. The editor copies its text and language codes into a `GTask`; translation runs on a worker thread, and the callback updates GTK widgets on the main thread. The UI remains responsive while the local service translates.

## LibreTranslate client

`src/api/http_client.c` sends JSON POST requests with libcurl, applies connection and total timeouts, validates TLS, and limits response size. `src/api/translator.c` builds and parses the LibreTranslate JSON protocol using JSON-GLib. It returns UTF-8 output or a `GError` and is independent of GTK.

The client uses `AUTOTRANSLATE_API_URL` and optional `AUTOTRANSLATE_API_KEY`. `scripts/start_translation.sh` sets the URL to a managed local service by default. An explicitly configured external endpoint is also supported.

## Setup and service lifecycle

`scripts/install_dependencies.sh` checks dependencies using `/etc/os-release` and `pkg-config`. It supports Arch Linux, Ubuntu and Debian. Missing system packages are shown and require approval before pacman or apt runs; there is no full system upgrade.

`scripts/setup_python.sh` chooses a supported Python interpreter, prepares a project-local `.venv`, and installs the pinned LibreTranslate dependencies. The model package directory, Python runtime cache and service logs are under ignored `.runtime/`. The setup lock and content-based environment directory prevent simultaneous `make` installations and unnecessary dependency reinstalls.

`scripts/start_translation.sh` binds LibreTranslate exclusively to `127.0.0.1`, restricts it to English/French/Vietnamese, checks the service and all six translation directions, and runs the GTK application while it owns the service child. Its exit and signal handlers stop only that child process. It never searches for or kills a process by port. If the preferred port is occupied, it selects a free loopback port. Logs are written to `.runtime/logs/libretranslate.log`.

Argos model packages are downloaded on initial setup and cached locally. LibreTranslate supports pivoting through English for language pairs without direct models. After the first successful setup, the service and translations use the local cache without a network dependency.

## Build and tests

`make` prepares native build dependencies if missing and builds `build/autotranslate`. `make test` runs deterministic parser, HTTP-client, translator and GTK asynchronous tests without installing Python packages, starting LibreTranslate, or accessing the internet. `make test-integration` performs actual translations through the managed service or an explicit external endpoint.

`make clean` removes only build products. It leaves Python packages, model caches, logs and translation history intact. No Docker service is used; LibreTranslate owns local translation inference.
