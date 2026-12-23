# AGENTS.md

Instructions for AI coding agents working on JANUS, a freestanding C17 kernel for x86_64 and aarch64.
The documentation is the source of truth; this file only points to it and adds what an agent needs to work safely.

## Read first

| Topic | Where |
|---|---|
| What JANUS is, design principles | [docs/00-overview.md](docs/00-overview.md) |
| Dependencies, presets, building, testing | [docs/01-getting-started.md](docs/01-getting-started.md) |
| Layers L0–L7, the same-layer rule, enforcement | [docs/02-architecture.md](docs/02-architecture.md) |
| Coding style, naming, file layout | [docs/03-conventions.md](docs/03-conventions.md) |
| Host tools in `tools/` | [docs/04-tools.md](docs/04-tools.md) |
| Test suites (ktest, smoke) | [kernel/tests/README.md](kernel/tests/README.md) |
| A module's specifics | the `README.md` in its directory |

## Before changing code

- **Find the layer first.** A dependency may only point to a lower layer; CMake rejects anything else at configure time. Resolve a same-layer need as [docs/02-architecture.md](docs/02-architecture.md) describes, never by adding the dependency.
- **Inline assembly** belongs in `kernel/L1-asm` only.
- **Generated files are not edited by hand:**
  - `config.h` comes from `kernel/L0-include/janus/config.h.in`;
  - `docs/generated/` is rewritten on every configure; commit it when the dependencies change;
  - the font in `kernel/L5-subsys/drivers/arch/shared/` comes from `psf2c` (see the README there).
- **Keep the docs in sync:** a change that makes a README or a `docs/` page wrong updates it in the same commit.

## Verifying a change

Use the CMake presets (`x86_64-gcc`, `x86_64-clang`, `aarch64-gcc`, `aarch64-clang`). A change is done when, for every affected architecture:

1. it builds with both compilers (`-Werror` is on);
2. `ctest --preset <preset> -R ktest` and `-R smoke` pass in a build configured with `-D JANUS_ENABLE_KTEST=ON -D JANUS_ENABLE_SMOKE_TESTS=ON`;
3. `lua scripts/format.lua` and `lua scripts/tidy.lua` pass.

New behaviour gets `KTEST()` cases in the module's `tests/` folder ([kernel/tests/ktest/README.md](kernel/tests/ktest/README.md)).

CI pins clang-format and clang-tidy 18.1.8 and needs CMake 3.25 for the presets; other versions can disagree.
The scripts warn when they fall back to another version. In that case, treat the CI steps in `.github/workflows/` as the reference and run them as written.

## Commits

- **Subject:** `<module>: <imperative summary>`, e.g. `memmap: add, sanitize and reserve`. Use `kernel:`, `docs:`, `ci:` or `cmake:` for changes across modules.
- **Body:** what was wrong or missing and why the change is right, wrapped at 72 columns.
- **One logical change per commit;** each commit must build and pass its tests.
- **Stage explicit paths:** `.gitignore` ignores build directories, but not loose files such as build logs in the repository root.
