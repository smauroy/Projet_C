CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -g -Iinclude
GTK_PACKAGE = gtk4
ENGINE_PACKAGES = glib-2.0 libcurl json-glib-1.0
GTK_CFLAGS = $(shell pkg-config --cflags $(GTK_PACKAGE))
GTK_LIBS = $(shell pkg-config --libs $(GTK_PACKAGE))
GLIB_CFLAGS = $(shell pkg-config --cflags glib-2.0)
GLIB_LIBS = $(shell pkg-config --libs glib-2.0)
ENGINE_CFLAGS = $(shell pkg-config --cflags $(ENGINE_PACKAGES))
ENGINE_LIBS = $(shell pkg-config --libs $(ENGINE_PACKAGES))

ifeq ($(OS),Windows_NT)
EXT = .exe
else
EXT =
endif

TARGET = build/autotranslate$(EXT)
PARSER_TEST = build/sentence_parser_test$(EXT)
HTTP_TEST = build/http_client_test$(EXT)
TRANSLATOR_TEST = build/translator_test$(EXT)
EDITOR_TEST = build/editor_async_test$(EXT)
SANITIZE_FLAGS = -fsanitize=address,undefined -fno-omit-frame-pointer
TRANSLATE_CLI = build/translate_cli$(EXT)
APP_SOURCES = src/main.c src/ui/editor.c src/core/sentence_parser.c src/core/config.c $(API_SOURCES) src/storage/save.c
API_SOURCES = src/api/http_client.c src/api/translator.c
CONFIG_SAVE_TEST = build/config_save_test$(EXT)

.PHONY: all install-deps setup run test test-sanitize test-integration check doctor clean help cli integration build-deps
# Installation and model preparation mutate shared state and are never parallelized.
.NOTPARALLEL:

all: build-deps $(TARGET)

build-deps:
	./scripts/install_dependencies.sh --build-only

install-deps:
	./scripts/install_dependencies.sh

setup: install-deps
	./scripts/setup_python.sh
	./scripts/start_translation.sh --prepare

run: all
	./scripts/run.sh --built

check: build-deps
	$(CC) $(CFLAGS) $(GTK_CFLAGS) $(ENGINE_CFLAGS) -Isrc -fsyntax-only $(APP_SOURCES)
	$(CC) $(CFLAGS) $(GLIB_CFLAGS) -Isrc -fsyntax-only src/core/config.c src/storage/save.c tests/config_save_test.c
	$(CC) $(CFLAGS) $(GLIB_CFLAGS) -Isrc -fsyntax-only src/core/sentence_parser.c tests/sentence_parser_test.c
	$(CC) $(CFLAGS) $(ENGINE_CFLAGS) -Isrc -fsyntax-only $(API_SOURCES) tools/translate_cli.c tests/http_client_test.c tests/translator_test.c
	$(CC) $(CFLAGS) $(GTK_CFLAGS) $(ENGINE_CFLAGS) -Isrc -fsyntax-only src/ui/editor.c src/storage/save.c tests/editor_async_test.c

$(TARGET): $(APP_SOURCES)
	@mkdir -p build
	$(CC) $(CFLAGS) $(GTK_CFLAGS) $(ENGINE_CFLAGS) -Isrc $(APP_SOURCES) -o $@ $(GTK_LIBS) $(ENGINE_LIBS)

$(PARSER_TEST): src/core/sentence_parser.c include/core/sentence_parser.h tests/sentence_parser_test.c
	@mkdir -p build
	$(CC) $(CFLAGS) $(GLIB_CFLAGS) -Isrc src/core/sentence_parser.c tests/sentence_parser_test.c -o $@ $(GLIB_LIBS)

$(HTTP_TEST): src/api/http_client.c src/api/http_client.h tests/http_client_test.c
	@mkdir -p build
	$(CC) $(CFLAGS) $(ENGINE_CFLAGS) -Isrc src/api/http_client.c tests/http_client_test.c -o $@ $(ENGINE_LIBS)

$(TRANSLATOR_TEST): $(API_SOURCES) src/api/http_client.h src/api/translator.h tests/translator_test.c
	@mkdir -p build
	$(CC) $(CFLAGS) $(ENGINE_CFLAGS) -Isrc $(API_SOURCES) tests/translator_test.c -o $@ $(ENGINE_LIBS)

$(EDITOR_TEST): src/ui/editor.c include/ui/editor.h src/storage/save.c include/storage/save.h src/core/config.c include/core/config.h $(API_SOURCES) tests/editor_async_test.c
	@mkdir -p build
	$(CC) $(CFLAGS) $(GTK_CFLAGS) $(ENGINE_CFLAGS) -Isrc src/ui/editor.c src/core/sentence_parser.c src/core/config.c src/storage/save.c $(API_SOURCES) tests/editor_async_test.c -o $@ $(GTK_LIBS) $(ENGINE_LIBS)

$(CONFIG_SAVE_TEST): src/core/config.c include/core/config.h src/storage/save.c include/storage/save.h tests/config_save_test.c
	@mkdir -p build
	$(CC) $(CFLAGS) $(GLIB_CFLAGS) -Isrc src/core/config.c src/storage/save.c tests/config_save_test.c -o $@ $(GLIB_LIBS)

$(TRANSLATE_CLI): $(API_SOURCES) src/api/http_client.h src/api/translator.h tools/translate_cli.c
	@mkdir -p build
	$(CC) $(CFLAGS) $(ENGINE_CFLAGS) -Isrc $(API_SOURCES) tools/translate_cli.c -o $@ $(ENGINE_LIBS)

test: check $(PARSER_TEST) $(HTTP_TEST) $(TRANSLATOR_TEST) $(EDITOR_TEST) $(CONFIG_SAVE_TEST)
	./$(PARSER_TEST)
	./$(HTTP_TEST)
	./$(TRANSLATOR_TEST)
	./$(EDITOR_TEST)
	./$(CONFIG_SAVE_TEST)

test-sanitize: build-deps
	@mkdir -p build/sanitize
	$(CC) $(CFLAGS) $(SANITIZE_FLAGS) $(GLIB_CFLAGS) -Isrc src/core/sentence_parser.c tests/sentence_parser_test.c -o build/sanitize/sentence_parser_test $(GLIB_LIBS) $(SANITIZE_FLAGS)
	$(CC) $(CFLAGS) $(SANITIZE_FLAGS) $(ENGINE_CFLAGS) -Isrc src/api/http_client.c tests/http_client_test.c -o build/sanitize/http_client_test $(ENGINE_LIBS) $(SANITIZE_FLAGS)
	$(CC) $(CFLAGS) $(SANITIZE_FLAGS) $(ENGINE_CFLAGS) -Isrc $(API_SOURCES) tests/translator_test.c -o build/sanitize/translator_test $(ENGINE_LIBS) $(SANITIZE_FLAGS)
	$(CC) $(CFLAGS) $(SANITIZE_FLAGS) $(GLIB_CFLAGS) -Isrc src/core/config.c src/storage/save.c tests/config_save_test.c -o build/sanitize/config_save_test $(GLIB_LIBS) $(SANITIZE_FLAGS)
	$(CC) $(CFLAGS) $(SANITIZE_FLAGS) $(GTK_CFLAGS) $(ENGINE_CFLAGS) -Isrc src/ui/editor.c src/core/sentence_parser.c src/core/config.c src/storage/save.c $(API_SOURCES) tests/editor_async_test.c -o build/sanitize/editor_async_test $(GTK_LIBS) $(ENGINE_LIBS) $(SANITIZE_FLAGS)
	ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1 ./build/sanitize/sentence_parser_test
	ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1 ./build/sanitize/http_client_test
	ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1 ./build/sanitize/translator_test
	ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1 ./build/sanitize/config_save_test
	ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1 ./build/sanitize/editor_async_test

test-integration: all
	@if [ -n "$$AUTOTRANSLATE_API_URL" ]; then \
		./scripts/install_dependencies.sh && ./scripts/start_translation.sh --prepare; \
	else \
		./scripts/setup_python.sh && ./scripts/start_translation.sh --prepare; \
	fi

doctor:
	-./scripts/install_dependencies.sh --check-only
	@echo "Python environment: $$(test -x .venv/bin/libretranslate && echo ready || echo not-yet-created)"
	@echo "Model cache: $$(test -f .runtime/models.verified && echo verified || echo not-yet-verified)"

cli: build-deps $(TRANSLATE_CLI)

integration: test-integration

clean:
	rm -rf build

help:
	@echo "AutoTranslate targets:"
	@echo "  make              Check C dependencies and build the GTK4 application"
	@echo "  make test         Run deterministic, offline unit tests"
	@echo "  make test-sanitize Run tests with AddressSanitizer and UndefinedBehaviorSanitizer"
	@echo "  make setup        Prepare dependencies, Python service and local models"
	@echo "  make run          Prepare and launch the app with local LibreTranslate"
	@echo "  make test-integration  Run real translations through local/external LibreTranslate"
	@echo "  make install-deps Install missing system dependencies after approval"
	@echo "  make doctor       Check dependencies and local setup state"
	@echo "  make clean        Remove build outputs only"
