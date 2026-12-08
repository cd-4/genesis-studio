# Contributing to Genesis Studio

Thanks for helping! A few guidelines:

## Development setup

See the build instructions in the [README](README.md). After building, run the tests:

```sh
ctest --test-dir build --output-on-failure
```

- The UI smoke test (`GenesisStudio --smoke-test`) opens a demo project offscreen, visits every view and
  dialog, and fails on any QML warning. Keep it green.
- `GenesisStudio --demo /tmp/demo --view scenes` opens a sample project, which is handy for UI work.
- To try generation without API keys, pick the **Mock** models in Preferences → Default models.

## Code layout and style

- `src/` holds the core (C++20, Qt 6, no UI); `qml/` holds the user interface.
- Logic belongs in C++ where it can be tested. QML should stay presentational.
- Format C++ with `clang-format` (`.clang-format` is in the repo).
- Every source file starts with `// SPDX-License-Identifier: MIT`.
- Bind model data to `value:` on `Field`/`TextArea2`, never to `text:`. `value` only updates the
  editor while it is not focused, so background changes never overwrite what someone is typing.
- In layouts, give long single-line texts `Layout.fillWidth` with `elide` or `wrapMode`. Otherwise they
  push their layout wider than the window.

## Changing the project format

Bump `Project::SchemaVersion` and add a migration when on-disk JSON changes incompatibly, and
update [docs/project-format.md](docs/project-format.md).

## Provider adapters

See [docs/providers.md](docs/providers.md). Adapters must never log or persist API keys, and must keep
the `refs` order: the prompt refers to "reference image N".

## Pull requests

- Keep each PR focused, with tests for core changes.
- Make sure CI passes on all three platforms.
