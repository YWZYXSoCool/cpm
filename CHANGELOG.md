# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

## [0.0.1] - 2026-12-13

### Added

Initial release of cpm, a C project manager driven by `cpm.json`.

**For users**

- Commands: `build`, `clean`, `run`, `fmt`, `add`, `remove`, `install` (`i`), `uninstall`, `new`, `init`.
- Debug and release builds (`build --release`) with `clang` as the default compiler.
- A single `BuildConfig` form shared by the project and its dependencies: `cc`, `cflags`, `defines`, `include_dirs`, `sources`, passed to the compiler as `-I`, `-D` and flags.
- Glob-based `sources` with recursive `**` matching, plus `fmt` / `fmt --check` integration with clang-format.
- Dependency management without version resolution: declarations in `deps`, sources in `vendor/`, `git clone --depth 1` on `install`, idempotent `i` and `uninstall`.
- Inline `cpm` build config for dependencies that are not cpm projects; config precedence is the dependency's own `cpm.json` `build` section, then the inline `cpm` object.
- A build pre-check that reports declared dependencies which are not installed.
- Validation of dependency and project names against path traversal (`/`, `\`, `:`, `..`) before cloning or deleting files.
- `uninstall` handles read-only files on Windows.
- `new <name>` and `init` scaffolding that generates a ready-to-build `cpm.json` and `src/` directory.
- MIT license.

**For contributors**

- Source tree grouped by responsibility into `cli/`, `config/`, `dep/`, `platform/`, `common/`, with prefixed include paths.
- `argparse` and `cJSON` consumed as vendor dependencies instead of sources bundled in `src/`.
- GitHub Actions CI for Linux (clang) and Windows, and a release workflow publishing Linux/Windows binaries with SHA256 checksums and release notes generated from this file.
