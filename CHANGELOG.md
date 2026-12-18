# Changelog

Changes relevant to users of ctuff are documented here. For changes to the codebase and build infrastructure, see [CHANGELOG-DEV.md](CHANGELOG-DEV.md).

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [0.0.1] - 2026-12-13

### Added

Initial release of cpm, a C project manager driven by `cpm.json`.

- Commands: `build`, `clean`, `run`, `fmt`, `add`, `remove`, `install` (`i`), `uninstall`, `new`, `init`.
- Debug and release builds (`build --release`) with `clang` as the default compiler.
- Glob patterns in `sources` with recursive `**` matching, plus `fmt --check` for verifying formatting without changing files.
- Dependency management: declare dependencies in the project config, install their sources into `vendor/`, and remove them with `uninstall`. Repeating `install` is safe.
- Builds report any declared dependencies that have not been installed yet.
- `uninstall` handles read-only files on Windows.
- `new <name>` and `init` scaffolding that generates a ready-to-build `cpm.json` and `src/` directory.
