# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with
code in this repository.

## Project Overview

icpp-demos holds the example C++ smart contracts for
[icpp-pro](https://icpp-pro.onicai.com). Every subfolder of `canisters/` is a
standalone icpp-pro project (`icpp.toml` + `icp.yaml` + `src/` + `native/` +
`test/` + `demo.sh`): `api_reference`, `counter`, `counter4me`, `counters`,
`files`, `icrc1_client`, `memory`.

This repo is part of the icpp-pro repo family. The feature-development and
release process lives in `../icpp-pro/README-feature-guide.md` — follow it
when a change here relates to an icpp-pro feature or release.

## Role in the repo family

- **Depends on icpp-pro from PyPI**: `requirements.txt` pins
  `icpp-pro>=X.Y.Z` (bumped every icpp-pro release) plus black/pylint/mypy at
  the same versions as icpp-pro. `../icpp-pro`'s `make check-sibling-pins`
  verifies the pins.
- **Feeds the docs**: `../icpp-docs` `{%include%}`s files from this repo by
  relative path — especially `canisters/api_reference/src/`, whose demo
  functions appear verbatim in the API reference. Renaming or moving them
  breaks the docs build (`make -C ../icpp-docs mkdocs-build` to check).
- **Verification target**: `make all-tests` here is the "demos" leg of
  icpp-pro's `make siblings-verify-api` / `siblings-verify-full`.
- The `files` canister is the default subject of icpp-pro's
  `make upgrade-test`: its tests write files and re-verify them after a
  canister upgrade via the `run_after_upgrade` pytest marker.

## Common Commands

| Command                                        | Purpose                                              |
|------------------------------------------------|------------------------------------------------------|
| `make all-tests`                               | Everything: static checks + native + deploy + pytest |
| `make all-static`                              | clang-format + black + pylint + mypy                 |
| `make all-canister-native`                     | Build & run every canister's Mock IC executable      |
| `make all-canister-deploy-local-pytest`        | Build wasm, deploy to local networks, pytest         |
| `make all-canister-deploy-local-pytest JOBS=1` | Same, serial, with live output (debugging)           |
| `... CANISTERS=files`                          | Either `all-canister-*` target, for these canisters  |

The native tests in Candid text (`mockIC.run_test_text`) run `didc`: install it
once with `make install-didc` from icpp-pro's root.

The native tests run `build-native/mockic.exe` through `icpp run-native`, under
a memory guard. Never run `mockic.exe` directly: natively nothing caps its
memory, so a bug that allocates without limit fills the host's memory within
minutes. Over the limit (`NATIVE_MAX_GB ?= 0.5` for `make all-canister-native`;
4 GiB, the IC's wasm32 heap limit, for a plain `icpp run-native`), the guard
kills the run, prints an ERROR and fails, in CI too. A debugger on
`mockic.exe` is the one exception.

Python environment: the icpp-pro dev env with demos extras —
`make -C ../icpp-pro install-python-w-demos` (see
`../icpp-pro/README-contributors-guide.md`).

## What runs where

CI runs the full suite: `verify-dev.yml` (about 40 minutes) runs `make all-tests`
on every pull request that changes the demos, their scripts or the workflow, and
icpp-pro's `siblings-verify` calls it on its pushes. Its `verify-dev` check is
required for `main`; on a pull request that changes none of the files listed in
the workflow's `refs` job the tests are skipped, which counts as passed.
Pull request, icpp-pro and icpp-candid are tested at the branches of the same
name when those exist, else main.

Before each push, test the canisters a change touches, e.g.
`make all-canister-native CANISTERS=files` and
`make all-canister-deploy-local-pytest CANISTERS=files`. Without `JOBS`, a
quarter of the cores run at once; each canister builds with every core and
starts its own local network, so a higher `JOBS` can exhaust the machine.

## Contributing

The review process is icpp-pro's: see the Contributing section of
`../icpp-pro/README.md` (`/code-review` and `/security-review` until clean
before each push; CodeRabbit on GitHub never blocks). A change that spans repos
uses the same branch name in each. A fix that belongs in icpp-pro goes there
first, by handoff, not as a workaround here.

## Testing identity

Tests deploy and run as the explicit identity `icpp-demos-testing`
(`ICPP_PRO_TEST_IDENTITY`), auto-created by the Makefile. The machine-wide
active identity (`icp identity default`) is never read or written.
