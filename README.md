# AutoTranslate

AutoTranslate is a C11 writing editor built with GTK4 and GLib. It detects completed sentences as the user types, translates them asynchronously through LibreTranslate, and displays translations below the original text. The original document stays intact while the user continues writing.

Automatic sentence endings include `.`, `?`, `!`, `...` and `…`. Punctuation bursts are treated as one ending. A short debounce groups rapid edits, while unchanged sentences keep their cached translations. Removed or edited sentences invalidate obsolete results. The **Traduire** button can translate an unfinished document manually.

The parser uses small UTF-8 heuristics for decimal numbers, common abbreviations, initials, URLs, email addresses, closing quotes and brackets. It is not a full linguistic parser; ambiguous abbreviations and unusual URL punctuation may still need manual translation. Source-language selection is manual.

## Quick Start

```bash
git clone REPOSITORY_URL
cd Projet_C
make
make test
make run
```

`make run` checks native dependencies, asks before installing missing system packages, builds the application, prepares an isolated Python environment and starts the managed local LibreTranslate service. First setup downloads the French, English and Vietnamese models; later launches reuse the local cache. Docker is not required. The application remains C11; Python is used only for service setup and LibreTranslate.

Supported Linux distributions: Arch Linux, Ubuntu and Debian. Supported languages: French (`fr`), English (`en`) and Vietnamese (`vi`). LibreTranslate uses direct model pairs where available and can pivot through English for other directions.

## Development commands

| Command | Purpose |
|---|---|
| `make` | Check native dependencies and build the GTK application. |
| `make check` | Compile-check application and test sources. |
| `make test` | Run deterministic parser, HTTP, translator and GTK async tests. |
| `make test-sanitize` | Run tests with AddressSanitizer and UndefinedBehaviorSanitizer. |
| `make test-integration` | Verify all six real translation directions with LibreTranslate. |
| `make doctor` | Report native dependencies and local setup/cache state. |
| `make run` | Prepare the service, launch the app and stop its owned service on exit. |
| `make clean` | Remove build outputs only. |

The integration test needs a working LibreTranslate service and its models. The unit and GTK mock tests do not require model downloads or Internet access.

See [README_SETUP.md](README_SETUP.md) for setup and troubleshooting, [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for implementation details, and [docs/DEMO.md](docs/DEMO.md) for a reproducible demonstration.

## Authors and license

Created by Séverine and Huy. Distributed under the MIT License; see [LICENSE](LICENSE).
