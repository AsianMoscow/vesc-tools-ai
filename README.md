# VESC Tools AI

[English](README.md) | [Русский](README.ru.md)

A console tool for AI agents compatible with VESC® Software.

The project is a CLI layer over the original [VESC Tool](https://github.com/vedderb/vesc_tool). Instead of a graphical interface it provides machine-readable JSON/JSONL output so an external AI agent can discover a controller, read diagnostics and telemetry, inspect and change settings, create backups, and safely restore them.

> **Status (2026-12-22):** the MVP is implemented in C++/Qt (30 CLI commands), with configuration backup/restore/diff, validation, local offline Git configuration history, JSON schemas, Windows x64 build and packaging scripts, and automated tests. Verified on Linux: build and **188 checks, 0 failures**. Verified on Windows 11: native MSVC build, packaging, and host-side Git history. On a real 75/100 V2 controller (firmware 6.06) USB diagnostics, ADC1/ADC2 telemetry, configuration reads/writes, backups and BEFORE history commits have been checked. Remaining work is tracked in [`.ai/tasks/INDEX.md`](.ai/tasks/INDEX.md).

## Branches

| Branch | Purpose |
|---|---|
| `dev` | Development branch, default branch on GitHub |
| `main` | Stable, verified versions |

## Quick start for AI agents

```bash
git clone --recurse-submodules https://github.com/AsianMoscow/vesc-tools-ai.git
cd vesc-tools-ai
git switch dev
```

Read in this order:

1. [`AGENTS.md`](AGENTS.md) — mandatory rules and safety constraints.
2. [`.ai/CONTEXT.md`](.ai/CONTEXT.md) — current project state.
3. [`.ai/HANDOFF.md`](.ai/HANDOFF.md) — where the previous session stopped.
4. [`.ai/tasks/INDEX.md`](.ai/tasks/INDEX.md) — atomic tasks for handoff to another agent.
5. Relevant documents in `docs/`.

## Features

- **Discovery:** list serial ports, scan for controllers, read firmware/UUID/hardware information, CAN discovery and CAN forwarding.
- **Diagnostics and telemetry:** status, faults, diagnostics, JSONL stream with `monitor`, field filtering, on-demand ADC1/ADC2 readings.
- **Configuration:** read/list/describe parameters, strict validation against firmware metadata, dry-run by default, explicit `--apply` for changes, automatic backup, post-write verification, diff and restore.
- **Local Git history:** every device access creates a `BEFORE` snapshot in `device/<uuid>/<section>` branches; successful writes create an `AFTER` snapshot with a detailed commit message. Offline commands include `history log/show/diff/verify/export/restore`.
- **Machine-readable contract:** versioned JSON envelopes, structured errors and exit codes, per-command JSON Schemas including argument descriptions (`schema <command>`).
- **Safety:** read-only by default; motor control, firmware upload, LispBM, BMS, Bluetooth, GUI, MCP server and built-in AI are out of MVP scope.

Out of MVP scope: GUI, motor control/spinning tests/current or RPM commands, firmware flashing, LispBM, BMS, Bluetooth, MCP server, built-in AI, Linux release build.

## Requirements

- **Target platform:** Windows x64.
- **Build:** C++17, CMake ≥ 3.24, Ninja or Visual Studio generator, MSVC Build Tools (or clang + lld cross-build on Linux), Qt 6.12.0 with `Core`, `Network`, `SerialPort`.
- **Runtime:** `git` must be available in `PATH` because local configuration history uses the external Git CLI.
- Linux host with clang 18 and Qt 6.12.0 is used for development tests; the Linux binary is not an MVP artifact.

## Build

Windows (PowerShell, Qt at `C:/Qt/6.12.0/msvc2022_64`):

```powershell
.\scripts\build.ps1 -QtRoot "C:/Qt/6.12.0/msvc2022_64"
.\scripts\test.ps1 -QtRoot "C:/Qt/6.12.0/msvc2022_64"
.\scripts\package-win64.ps1 -QtRoot "C:/Qt/6.12.0/msvc2022_64"
```

Manual CMake build on Windows:

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_PREFIX_PATH="C:/Qt/6.12.0/msvc2022_64" `
  -DMOTOR_CLI_BUILD_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

Linux development build and tests:

```bash
bash scripts/test.sh
```

Cross-build of `motor-cli.exe` from Linux:

```bash
bash scripts/cross-build-win64.sh
```

The resulting executable is `motor-cli.exe` (on Windows Ninja: `build/bin/motor-cli.exe`; Visual Studio generator: `build/bin/<Config>/motor-cli.exe`). Packaging creates `dist/motor-cli-win64` with the executable, Qt DLLs, VC++ CRT, `icuuc.dll`, `LICENSE` and `NOTICES.md`.

See [`docs/BUILD.md`](docs/BUILD.md) for details.

## Quick start

```powershell
motor-cli.exe commands --compact
motor-cli.exe capabilities --compact
motor-cli.exe ports --compact
motor-cli.exe scan --compact
motor-cli.exe status --port COM5 --compact
```

Example `status` envelope:

```json
{
  "ok": true,
  "api_version": "1.0",
  "command": "status",
  "data": {
    "voltage_v": 63.1,
    "motor_current_a": 0.0,
    "input_current_a": 0.0,
    "erpm": 0,
    "mosfet_temp_c": 32.5,
    "motor_temp_c": -75.3,
    "adc1_v": 0.845,
    "adc2_v": 3.4,
    "fault": "FAULT_CODE_NONE"
  }
}
```

Reading configuration and preparing a change:

```powershell
motor-cli.exe config get motor l_current_max --port COM5
motor-cli.exe config set motor l_current_max 40 --port COM5 --dry-run
# Show the diff to the owner and obtain explicit permission before --apply
```

Device access should include request metadata for local history:

```powershell
motor-cli.exe status --port COM5 --request-id REQ-001 `
  --request-text "Show controller status" --reason "Diagnostics"
```

## JSON output and AI integration

- `stdout` contains one JSON envelope (or JSONL for `monitor`); diagnostics go to `stderr` with `--verbose`.
- Use `--compact` to save tokens and `--fields` to limit `status`/`monitor` fields.
- Discover the contract with `motor-cli commands --compact` and `motor-cli schema <command> --compact`.
- Exit codes 0–10 are documented in [`docs/CLI.md`](docs/CLI.md); error codes and `retryable` semantics are in [`docs/JSON_API.md`](docs/JSON_API.md).
- **Never retry a write automatically after a timeout or connection failure.**
- **The AI agent must not run `--apply`, `config restore --apply` or `history restore --apply` without explicit owner permission in the current task.**

## Safe workflow

1. Read `motor-cli capabilities` and `motor-cli commands`.
2. Identify the port and controller (`ports`, `scan`, `info`).
3. Read diagnostics/configuration freely; each device command creates a mandatory `BEFORE` history commit.
4. Run any change with `--dry-run` first and show the result, risks and backup plan to the owner.
5. With explicit permission, run `--apply`, verify `verified: true`, check automatic backup and `history.after_commits`, then read back the value.
6. On timeout/connection failure or verification failure, do not repeat the write automatically; inspect the state and propose recovery.

Read [`docs/SAFETY.md`](docs/SAFETY.md) before working with hardware.

## Documentation

| Document | Contents |
|---|---|
| [`docs/PROJECT.md`](docs/PROJECT.md) | Goals, requirements, scope |
| [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) | Architecture and module interactions |
| [`docs/UPSTREAM.md`](docs/UPSTREAM.md) | Upstream repository, patches and update rules |
| [`docs/PROTOCOL.md`](docs/PROTOCOL.md) | Controller protocol |
| [`docs/CLI.md`](docs/CLI.md) | CLI command specification |
| [`docs/JSON_API.md`](docs/JSON_API.md) | JSON responses, errors and schemas |
| [`docs/CONFIGURATION.md`](docs/CONFIGURATION.md) | Configuration parameters, backup and restore |
| [`docs/GIT_HISTORY.md`](docs/GIT_HISTORY.md) | Local Git configuration history |
| [`docs/COMMIT_FORMAT.md`](docs/COMMIT_FORMAT.md) | History commit message format |
| [`docs/SAFETY.md`](docs/SAFETY.md) | Hardware safety rules |
| [`docs/BUILD.md`](docs/BUILD.md) | Build instructions |
| [`docs/TESTING.md`](docs/TESTING.md) | Testing methodology and checklists |
| [`docs/ROADMAP.md`](docs/ROADMAP.md) | Project stages and versions |
| [`docs/AI_GUIDE.md`](docs/AI_GUIDE.md) | External AI agent guide |
| [`examples/`](examples/README.md) | Safe usage scenarios |

## AI agent memory (`.ai/`)

| File | Purpose |
|---|---|
| [`.ai/CONTEXT.md`](.ai/CONTEXT.md) | Current project state |
| [`.ai/TASKS.md`](.ai/TASKS.md) | Task list and statuses |
| [`.ai/tasks/INDEX.md`](.ai/tasks/INDEX.md) | Atomic tasks for handoff between agents |
| [`.ai/checklists/`](.ai/checklists/) | Hardware, CAN, custom configuration, history and VESC Tool comparison checklists |
| [`.ai/prompts/`](.ai/prompts/) | Prompts for starting, executing, verifying and handing off work |
| [`.ai/PROGRESS.md`](.ai/PROGRESS.md) | Completed work log |
| [`.ai/DECISIONS.md`](.ai/DECISIONS.md) | Technical decisions |
| [`.ai/KNOWN_ISSUES.md`](.ai/KNOWN_ISSUES.md) | Known problems and limitations |
| [`.ai/HANDOFF.md`](.ai/HANDOFF.md) | Handoff to the next agent |

## License and trademarks

This project is distributed under the **GNU GPL v3 or later** (`GPL-3.0-or-later`), the same license as the original VESC Tool. The full text is in [`LICENSE`](LICENSE). When using VESC Tool code, copyright notices must be preserved and derivative works must disclose source code.

VESC is a registered trademark of Benjamin Vedder. This project is not affiliated with or endorsed by Benjamin Vedder or the VESC Project. The name `motor-cli` and this repository are not an official VESC Tool release; check trademark policy before distributing binary builds.

See [`docs/UPSTREAM.md`](docs/UPSTREAM.md) and [`docs/SAFETY.md`](docs/SAFETY.md).
