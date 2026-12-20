"""Runs the native tests for all canisters"""

import argparse
import sys
from pathlib import Path
import subprocess
import typer
from icpp.memory_guard import DEFAULT_MAX_GB
from icpp.run_shell_cmd import run_shell_cmd

from scripts.canister_filter import select_canisters

ROOT_PATH = Path(__file__).parent.parent


def main() -> int:
    """build-native and run mockic.exe, under the memory guard"""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--max-gb",
        type=float,
        default=DEFAULT_MAX_GB,
        help="memory limit of each native run, in GiB",
    )
    parser.add_argument(
        "--canister",
        action="append",
        help="test only this canister (repeatable); default: all canisters",
    )
    args = parser.parse_args()

    canister_paths = sorted(
        p for p in (ROOT_PATH / "canisters").glob("*") if (p / "icp.yaml").exists()
    )
    selected = select_canisters(canister_paths, args.canister)
    if selected is None:
        return 1
    canister_paths = selected
    for canister_path in canister_paths:
        typer.echo(f"====\nTesting canister: {canister_path.name}")

        configs = [file.name for file in canister_path.glob("*.toml")]
        for config in configs:
            try:
                typer.echo(f"--\nicpp build-native with config {config}")
                run_shell_cmd("icpp build-native --to-compile all", cwd=canister_path)

                typer.echo("--\nRun mockic.exe, under the memory guard")
                run_shell_cmd(
                    f"icpp run-native --max-gb {args.max_gb}", cwd=canister_path
                )

            except subprocess.CalledProcessError as e:
                typer.echo("--\nSomething did not pass")
                return e.returncode

    typer.echo("--\nCongratulations, everything passed!")
    try:
        typer.echo("💯 🎉 🏁")
    except UnicodeEncodeError:
        typer.echo(" ")
    return 0


if __name__ == "__main__":
    sys.exit(main())
