<!--
SPDX-FileCopyrightText: 2026 Siavosh Kasravi <siavosh.kasravi@gmail.com>

SPDX-License-Identifier: CC0-1.0
-->

# AGENTS.md

Guidance for AI coding agents working in this repository.

## Project

Alpaka is a KDE Kirigami client for LLM wrappers (e.g. Ollama). It has a QML
front end backed by a C++ shared library, `KLLMCore`.

## Tech stack

- C++20, Qt 6 (>= 6.6), KF6 (>= 6.0), Kirigami + KirigamiAddons 1.12, ECM.
- CMake + Ninja, driven by `CMakePresets.json`. Build dirs are `build-<preset>`.

## Repository layout

- `src/core/` — the `KLLMCore` shared library (public C++ API).
  - `KLLMContext` — conversation history, system prompt, and `@[[...]]`
    mention/attachment parsing.
  - `KLLMInterface` — server connection, model list, `ready`/`hasError`,
    `reload()`.
  - `KLLMReply` — network reply wrapper.
  - `KLLMRequest`, `KLLMConstants` (`ApiStyle`: Ollama / OpenAIChat /
    OpenAIResponses), `kllmcoresettings.kcfgc`.
  - `KLLMStreamDecoder` — internal plumbing, not public API: buffers a byte
    stream and hands back parsed JSON chunks, hiding the NDJSON vs SSE framing
    differences between the API styles.
  - `autotests/` — the unit tests run by ctest. `tests/` is an empty placeholder
    that CMake still adds.
- `src/apps/` — the `alpaka` executable.
  - C++: `ChatModel` (the QML-exposed chat model that bridges to `KLLMCore`),
    `controller`, `windowcontroller`, `systemtray`, `main`.
  - `qml/` — the Kirigami UI (`ChatView`, `ConfigurationView`, settings pages,
    `MessageDelegate`, etc.).

## Build, run, test

```sh
cmake --preset dev                 # configure into build-dev/ — run this first
cmake --build --preset dev         # build
./build-dev/bin/alpaka             # run (needs an Ollama server on :11434)
ctest --test-dir build-dev                        # all tests
ctest --test-dir build-dev -R kllmcontexttest     # a single test
```

Only `build-dev-clang/` is configured in this checkout, so the `build-dev` paths
above need a configure first; `build-dev-clang` works as-is. Other presets:
`dev-clang`, `dev-mold`, `asan`, `unity`, `release`, `clazy`, `coverage`, `pch`,
`profile`. `ctest --preset <name>` also works for `dev`, `asan`, `unity`,
`coverage`.

## Formatting

clang-format is enforced by KDEClangFormat and a git pre-commit hook. Format
before committing:

```sh
cmake --build build-dev-clang --target clang-format
```

CI rejects unformatted code, so run this (or clang-format the changed files)
before every commit.

## Conventions and gotchas

1. **Manual moc includes.** AUTOMOC is on (via `KDECMakeSettings`), but every
   `Q_OBJECT` class — and every `Q_NAMESPACE` — ends its `.cpp` with
   `#include "moc_<ClassName>.cpp"` (tests use `moc_<testname>.cpp`). Replicate
   this when adding such a class, or the meta-object will not link.
2. **SPDX headers are required.** Every source file begins with
   `SPDX-FileCopyrightText:` and `SPDX-License-Identifier:`. CI runs REUSE
   lint. Match the neighboring file; code uses
   `GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL`.
3. **Register new files in CMake.** Library and app sources go in
   `target_sources(...)` in the relevant `CMakeLists.txt`; new QML files go in
   `ecm_target_qml_sources(...)` in `src/apps/CMakeLists.txt`. Tests are not
   listed there: add them with `add_kllmcore_test(<name>test.cpp)` in
   `src/core/autotests/CMakeLists.txt`, and give the test a matching
   `<name>test.h` — the macro compiles both.
4. **Core library exports.** Two macros come from two `generate_export_header`
   calls in `src/core/CMakeLists.txt`, because that command writes a single
   header per call:
   - `KLLMCORE_EXPORT` (`kllmcore_export.h`) for public classes. Add the header
     name to `ecm_generate_headers(...) HEADER_NAMES` to surface it as a
     camelcase header; `KLLMRequest` and `KLLMStreamDecoder` are not listed
     there, so the list is not yet a complete record of the public API.
   - `KLLMCORE_INTERNAL_EXPORT` (`kllmcore_internal_export.h`) for classes that
     are compiled and installed but deliberately not part of the documented
     surface, such as `KLLMStreamDecoder`.
5. **i18n.** Wrap user-facing strings with `i18n()`/`i18nc()` in both C++ and
   QML. `Messages.sh` extracts them into the `po/alpaka.pot` template; the
   `po/<lang>/alpaka.po` files are managed by the KDE translation infrastructure
   and must not be edited by hand.
6. **QML exposure.** C++ types exposed to QML use `QML_ELEMENT`
   (QtQmlIntegration) in the `org.kde.alpaka` module. Singletons
   (`AlpakaSettings`, `Controller`) cannot use `QML_ELEMENT` and are registered
   in `main.cpp` with `qmlRegisterSingletonInstance`. Note that `ChatModel` is
   registered twice — `QML_ELEMENT` plus a redundant
   `qmlRegisterType<ChatModel>("org.kde.alpaka", 0, 1, ...)` at version 0.1
   against a module declared `VERSION 1.0`; prefer `QML_ELEMENT` for new types.
7. **Logging.** Use the `KLLMCORE_LOG` category via `kllmcore_debug.h`
   (`qCInfo`/`qCWarning`), not bare `qDebug`.
8. **Settings.** `kllmcoresettings.kcfgc` generates `KLLMCoreSettings`; access
   it via `KLLMCoreSettings::self()`.
9. **Never hand-edit generated files.** `kllmcoresettings.h`, `kllmcore_debug.h`,
   `alpaka-version.h`, `config-alpaka.h` and both export headers are produced in
   the build directory. Change the `.kcfgc`, the logging category declaration, or
   the CMake call instead.
10. **Do not break the packaging and CI surfaces.** `.gitlab-ci.yml`,
    `.kde-ci.yml`, `.craft.ini`, `.flatpak-manifest.json`,
    `org.kde.alpaka.metainfo.xml` and `org.kde.alpaka.desktop` are checked by CI,
    which also runs an appstream validation test.

## Commits

Keep subject lines short and imperative (see `git log`). Agent-assisted commits
carry a `Co-authored-by:` trailer.

## Workflow & task approach

- Consult official documentation and man pages when using a tool or technology —
  first what is installed locally, then the web.
- When adding a function or a whole feature, write the tests first.
- Resolve LSP/linter errors before committing.
- Run all tests before committing, and commit only if they pass.
- Present alternative solutions for an issue, implement the one the developer
  chooses, then ask for approval of the changes and afterwards whether to commit
  them. Never commit without explicit confirmation.
- Give the developer instructions for testing the changes when applicable.
- Follow KDE guidelines and policies.
- Do not use the `ask_user_question` tool — its rendering is broken in this
  client. Ask questions in plain text instead.