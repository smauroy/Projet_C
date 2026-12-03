# AutoTranslate architecture

## Native application

`src/main.c` loads `etc/config.ini` through `src/core/config.c`, initializes the configured history directory, then starts `GtkApplication`; `src/ui/editor.c` builds the GTK4 editor. The sentence parser in `src/core/sentence_parser.c` uses GLib and does not depend on GTK. Public module headers live under `include/` (`core/`, `storage/`, and `ui/`). Successful translations are appended to local history through `src/storage/save.c`.

The application and UI are written in C11. The editor waits briefly after each `GtkTextBuffer::changed` signal so multi-step replacements and paste operations settle before it reconciles completed sentences. A sentence can end with `.`, `?`, `!`, `...` or `…`; punctuation bursts are treated as a single ending. The UTF-8 parser ignores decimal points between digits, common abbreviations before a following name, and likely internal periods in URLs and email addresses. Each sentence has an identity, original text and optional translation. Reconciliation matches identical sentence text in document order, preserving cached translations; new sentences enter a FIFO queue. Deleting or changing a sentence removes its old visible result, and a late reply is discarded if the sentence is no longer complete or the language pair has changed.

Only one automatic request is in flight at a time, so phrases are sent in document order and output is rendered in document order even while typing continues. A language change invalidates the displayed sentence cache and schedules translations using the new pair. A request copies its text and language codes into its `GTask`; network work runs on a worker and callbacks update GTK widgets only on the main thread. The task holds the editor root alive until callback completion. The manual **Traduire** action remains available for an unfinished document; its result is discarded if the document or language pair changed while it was running.

This is a set of small segmentation heuristics, not a linguistic diff engine. Abbreviation, initial, decimal, email and URL recognition is intentionally conservative and cannot resolve every context; unusual cases may need manual translation. Newline alone does not end a sentence. Reordering text can cause retranslations when sentence order changes. Source-language auto-detection is not implemented.

## LibreTranslate client

`src/api/http_client.c` sends JSON POST requests with libcurl, applies connection and total timeouts, validates TLS, and limits response size. `src/api/translator.c` builds and parses the LibreTranslate JSON protocol using JSON-GLib. It returns UTF-8 output or a `GError` and is independent of GTK.

The client uses `AUTOTRANSLATE_API_URL` and optional `AUTOTRANSLATE_API_KEY`. `scripts/start_translation.sh` sets the URL to a managed local service by default. An explicitly configured external endpoint is also supported. The C client accepts HTTPS for remote endpoints and HTTP only on loopback.

## Setup and service lifecycle

`scripts/install_dependencies.sh` checks dependencies using `/etc/os-release` and `pkg-config`. It supports Arch Linux, Ubuntu and Debian. Missing system packages are shown and require approval before pacman or apt runs; there is no full system upgrade.

`scripts/setup_python.sh` chooses a supported Python interpreter, prepares a project-local `.venv`, and installs the pinned LibreTranslate dependencies. The model package directory, Python runtime cache and service logs are under ignored `.runtime/`. The setup lock and content-based environment directory prevent simultaneous `make` installations and unnecessary dependency reinstalls.

`scripts/start_translation.sh` binds LibreTranslate exclusively to `127.0.0.1`, restricts it to English/French/Vietnamese, verifies API language support, and runs the GTK application while it owns the service child. On initial model setup and on explicit `make test-integration`, it exercises all six translation directions; subsequent normal launches check that the cached model files remain present instead of repeating six model inferences. Its exit and signal handlers stop only that child process. It never searches for or kills a process by port. If the preferred port is occupied, it selects a free loopback port. Logs are written to `.runtime/logs/libretranslate.log`.

Argos model packages are downloaded on initial setup and cached locally. LibreTranslate supports pivoting through English for language pairs without direct models. After the first successful setup, the service and translations use the local cache without a network dependency.

## History and ownership

`etc/config.ini` selects the history directory with `[fichiers] historique=...`; the shipped default is the ignored `data/` directory. Relative paths are resolved from the application's working directory, and the directory is created as needed. `src/storage/save.c` appends original text, translated text and language labels as length-prefixed byte strings in `history.bin`, then regenerates `history.txt` as a readable export. It does not serialize C structs or pointers. The format uses native-endian `int` lengths, has a fixed 10,000-byte text limit, and has no reader exposed in the GTK interface; history is persisted but cannot currently be browsed in-app. File corruption is detected while exporting without overwriting the last readable export, but automatic recovery is not implemented. Existing history files are not automatically migrated or deleted; point the setting at their directory to retain access.

`EditorState` is attached to the root widget with a destroy notifier. The notifier frees sentence state and removes a pending GLib timeout. Each `GTask` references the root widget; its task data owns copies of its strings and is freed when the task is finalized. The worker owns and frees its `Translator`; HTTP responses and JSON objects are released within their modules.

## Build and tests

`make` prepares native build dependencies if missing and builds `build/autotranslate`. `make test` runs deterministic parser, HTTP-client, translator and GTK asynchronous tests without installing Python packages, starting LibreTranslate, or accessing the internet. `make test-sanitize` builds and runs the same test executables with AddressSanitizer and UndefinedBehaviorSanitizer; leak checking is disabled because GTK/GLib own process-wide allocations. `make test-integration` performs actual translations through the managed service or an explicit external endpoint.

`make clean` removes only build products. It leaves Python packages, model caches, logs and translation history intact. No Docker service is used; LibreTranslate owns local translation inference.

## Main flow

```mermaid
flowchart TD
  A[GtkTextBuffer changed] --> B[120 ms coalescing timeout]
  B --> C[GLib sentence parser]
  C --> D{Phrase unchanged and cached?}
  D -- Yes --> E[Reuse translation]
  D -- No --> F[FIFO sentence queue]
  F --> G[GTask worker]
  G --> H[Local LibreTranslate HTTP API]
  H --> I[Main-thread callback]
  I --> J{Sentence identity still present?}
  J -- Yes --> K[Update ordered translation and history]
  J -- No --> L[Discard stale result]
```
