# AutoTranslate — project status

## Current branch: `feature/automatic-setup`

| Work item | Status | Notes |
|---|---|---|
| C11 and GTK4 application | Done | Native editor, sentence parser and history system are retained. |
| LibreTranslate HTTP backend | Done | libcurl + JSON-GLib client, errors, timeout and deterministic tests. |
| GTK asynchronous translation | Done | `GTask` worker keeps the GTK main loop responsive. |
| Automatic system setup | In progress | Arch, Ubuntu and Debian scripts check package availability and request approval before installation. |
| Isolated Python environment | In progress | Pinned LibreTranslate stack and project-local environment are implemented. |
| Local model setup and offline cache | In progress | Service startup verifies the six `fr`, `en`, `vi` directions and caches models under `.runtime/`. Real model installation still needs an online run. |
| Managed LibreTranslate lifecycle | In progress | Loopback binding, bounded readiness checks, port fallback, logs and owned-child cleanup are implemented. |
| CI and deterministic tests | Done | `make test` remains independent of models and network. |
| Fresh-clone and real-translation validation | Backlog | Run the automated setup with internet access and verify all real translation directions. |
| Manual desktop validation | Backlog | Check GTK behavior and responsiveness in a graphical session. |

## Next steps

1. Validate dependency installation on clean Arch, Ubuntu and Debian systems.
2. Run first-time Python/model setup with internet access and record real outputs.
3. Confirm offline startup after setup and test port fallback and cleanup on interruption.
4. Perform a manual GTK smoke test in a graphical session.
