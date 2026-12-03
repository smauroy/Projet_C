# AutoTranslate

AutoTranslate is a C11 writing editor built with GTK4 and GLib. It detects completed sentences as the user types, translates them asynchronously through local LibreTranslate, and displays the translation below the original text. The original document is never replaced.

Completed sentences ending in a period are translated automatically. Unfinished text stays untranslated until a period is added; the **Traduire** button can translate an unfinished document manually. Edits are coalesced briefly, unchanged completed sentences reuse their translation, deleted sentences disappear from the result, and replies for removed sentences or previous language selections are ignored. Source and target language selection is manual.

## Quick Start

```bash
git clone REPOSITORY_URL
cd Projet_C
make
make test
make run
```

`make run` can also be run directly. It checks system dependencies, asks before installing missing packages, builds the application, creates an isolated Python environment, downloads the French, English and Vietnamese models on first use, starts LibreTranslate on `127.0.0.1`, and stops its own service process when the app exits.

Docker is not required. The application remains written in C11; Python is used only for the local translation service and setup automation. The first setup needs Internet access for Python packages and translation models. Missing system packages may require sudo approval. Once setup completes, subsequent launches and translations work offline.

Supported Linux distributions: Arch Linux, Ubuntu and Debian. Supported languages: French (`fr`), English (`en`) and Vietnamese (`vi`). LibreTranslate uses direct language models where available and pivots through English for other supported routes.

See [README_SETUP.md](README_SETUP.md) for setup details and troubleshooting. See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for the application design.

The parser currently treats periods as sentence boundaries and protects decimal points such as `3.14`. It does not implement full linguistic abbreviation detection (`M. Dupont` can be split at `M.`), and `!` and `?` do not yet trigger automatic translation. Source-language auto-detection and an in-app history browser are not implemented; successful translations are persisted in local history files.
