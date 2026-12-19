# Changelog for maintainers

Changes to the codebase, build setup and CI are documented here. For user-facing changes, see [CHANGELOG.md](CHANGELOG.md).

The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added

- `src/cleanup.h`: cleanup attribute macros (`DEFINE_CLEANUP`, `AUTO`) for scope-based release.
- `src/error.h` / `src/error.c`: segmented `CtuffErr` codes, `ctuff_err_msg`, `ctuff_err_set`, `ctuff_err_fmt`, `ctuff_last_msg` and `g_last_err`.
- `CtuffExitCode`: map error categories to 8-bit process exit codes for CI.
- `src/build/build.h` / `src/build/build.c`: `ctuff_build`, the build engine moved out of `src/cli/command.c`; owns target dir resolution, source collection, compiler invocation and artifact hand-off.
- `src/cli/cmd_new.c`: `new_handler`, `init_handler` and project scaffolding helpers (`dir_name`, `valid_dir_name`, `create_default_config`, `init_in_dir`).
- `src/json.h`: `DEFINE_CLEANUP(cJSON)` so `cJSON *` values can be released with `AUTO(cJSON)`.
- `DEFINE_CLEANUP(BuildConfig)` in `src/config/build_config.h`.

### Changed

- Rename `cpm` to `ctuff`
- Flatten `src/common/` into `src/`
- Stack-allocate `Project` and `Strings` (and `BuildConfig` fields), keeping internal data on the heap with `AUTO` cleanup instead of `ss_new`/`ss_free`.
- Rename `Command`'s `fn` to `handler`.
- Sort includes in source files.
- Replace hand-written `error(...)` reporting and `return -1` with `CtuffErr` codes; print `ctuff_last_msg()` from a single exit point in `main`.
- Fill local temporaries in `project_load` / `build_config_from_json` and transfer ownership to `out` only on success.
- Replace `_Static_assert` with `static_assert` in `error.h` and `error.c`
- Split `src/cli/command.c`; it now keeps only `parse_options`, `Global` / `g_log_verbose`, the remaining handlers and the `commands[]` table.
- Replace `run_build` with `ctuff_build`; keep `collect_project_sources` file-local in `src/build/build.c`.
- Declare `new_handler` / `init_handler` in `src/cli/command.h`.
- Rename `CommandHanlder` to `CommandHandler`, fix `clean_hanlder` -> `clean_handler`.
- Anchor the build output pattern in `.gitignore` as `/build/` so `src/build/` is no longer ignored.
- Replace every `goto cleanup` / `goto fail` path with cleanup attributes (`AUTO`, `AUTO_FREE`) and early returns; no `goto` labels remain in `src/`.
- Manage `target_dir`, `artifact_path`, `config`, `vendor`, `manifest`, `content`, `arg` and `full` temporaries with `AUTO_FREE` / `AUTO(cJSON)` / `AUTO(BuildConfig)` instead of manual `free`, `cJSON_Delete` and `build_config_free` at each exit point.
- `project_load` / `build_config_from_json`: move the local `Project` / `BuildConfig` into `out` and zero it before returning, so cleanup leaves the transferred value alone.
- `append_config_args`: declare `arg` inside each loop body so it is released at the end of every iteration.
- `src/cleanup.h`: add `CLEANUP_NAME(name)` for the `ctuff_<name>_cleanup` identifier; `DEFINE_CLEANUP` and `AUTO` now both expand through it instead of repeating the token pasting.
- Correct `ci.yaml` and `release.yaml` so they can run correct compile command
- Type error-returning APIs as `CtuffErr` instead of `int`: `ss_add` / `ss_adopt` / `ss_finalize`, `ctuff_build`, `CommandHandler` and its handlers, `build_config_from_json`, `project_load`, `dep_*`, `glob_expand`, `write_file`, `ensure_dir`, `remove_path`, and the internal helpers that propagate their error codes; `run_command`, `parse_options`, boolean predicates and `ctuff_exit_code` keep `int`.

### Removed

- Stop tracking the local-only `compile_commands.json` and ignore it via `.gitignore`.
