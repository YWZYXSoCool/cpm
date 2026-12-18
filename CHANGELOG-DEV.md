# Changelog for maintainers

Changes to the codebase, build setup and CI are documented here. For user-facing changes, see [CHANGELOG.md](CHANGELOG.md).

The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added

- `src/cleanup.h`: cleanup attribute macros (`DEFINE_CLEANUP`, `AUTO`) for scope-based release.
- `src/error.h` / `src/error.c`: segmented `CtuffErr` codes, `ctuff_err_msg`, `ctuff_err_set`, `ctuff_err_fmt`, `ctuff_last_msg` and `g_last_err`.
- `CtuffExitCode`: map error categories to 8-bit process exit codes for CI.

### Chanaged

- Rename `cpm` to `ctuff`
- Flatten `src/common/` into `src/`
- Stack-allocate `Project` and `Strings` (and `BuildConfig` fields), keeping internal data on the heap with `AUTO` cleanup instead of `ss_new`/`ss_free`.
- Rename `Command`'s `fn` to `handler`.
- Sort includes in source files.
- Replace hand-written `error(...)` reporting and `return -1` with `CtuffErr` codes; print `ctuff_last_msg()` from a single exit point in `main`.
- Fill local temporaries in `project_load` / `build_config_from_json` and transfer ownership to `out` only on success.

### Removed

- Stop tracking the local-only `compile_commands.json` and ignore it via `.gitignore`.

## [0.0.1] - 2026-12-13

### Added

Initial development snapshot of cpm.
