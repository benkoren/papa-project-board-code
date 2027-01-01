# Project Status

All six incubator backport PRs (#1-#6) are merged on `main`.

## Housekeeping PR Stack

Merge PRs in numerical order (1 through 9). Each branch is stacked on the previous PR's branch and targets `main`.

| # | Chunk | Branch | Status |
|---|-------|--------|--------|
| 1 | VS Code / ESP-IDF developer setup and toolchain pinning | `housekeeping/1-vscode-and-toolchain` | In review (earlier in stack) |
| 2 | Repository, examples, and documentation cleanup | `housekeeping/2-repo-examples-docs` | In review (earlier in stack) |
| 3 | Servo channel allocation and error handling | `housekeeping/3-servo-channels-errors` | In review (earlier in stack) |
| 4 | Configuration saving, NVS, and flash wear | `housekeeping/4-config-nvs-flash` | In review (earlier in stack) |
| 5 | Concurrency, task settings, and error checks | `housekeeping/5-concurrency-tasks` | In review (earlier in stack) |
| 6 | Dead code, header hygiene, and small bug fixes | `housekeeping/6-dead-code-headers` | In review (earlier in stack) |
| 7 | Logging levels, named constants, and Wi-Fi Kconfig | `housekeeping/7-logging-constants` | In review (earlier in stack) |
| 8 | Code formatting (.clang-format) | `housekeeping/8-formatting` | In review (earlier in stack) |
| 9 | CI workflow, runner setup guide, and host unit tests | `housekeeping/9-ci-and-tests` | In review (this PR) |

## CI Runner Documentation

- Updated `docs/ci-runner-setup.md` for Forgejo Runner 13 with declarative `server.connections`, Docker-in-Docker, and Synology bind-mount troubleshooting.
- Switched the CI workflow to a node-free Git checkout and documented the required ownership of the runner data folder.
- Fixed the host unit tests to match the actual duration and configuration APIs.
- Limited CI push builds to `main`; pull requests still trigger builds on other branches.
