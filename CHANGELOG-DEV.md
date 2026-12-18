# Changelog for maintainers

Changes to the codebase, build setup and CI are documented here. For user-facing changes, see [CHANGELOG.md](CHANGELOG.md).

The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [0.0.1] - 2026-12-13

### Added

Initial development snapshot of cpm.

- Source tree grouped by responsibility into `cli/`, `config/`, `dep/`, `platform/`, `common/`, with prefixed include paths.
- `argparse` and `cJSON` consumed as vendor dependencies instead of sources bundled in `src/`.
- GitHub Actions CI for Linux (clang) and Windows, and a release workflow publishing Linux/Windows binaries with SHA256 checksums and release notes generated from `CHANGELOG.md`.
