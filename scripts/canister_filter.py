"""Helpers shared by the scripts that loop over the canisters."""

from pathlib import Path
from typing import List, Optional

import typer


def select_canisters(
    canister_paths: List[Path], names: Optional[List[str]]
) -> Optional[List[Path]]:
    """The canisters named by --canister (all when none); None for an unknown name."""
    if not names:
        return canister_paths
    available = {p.name for p in canister_paths}
    unknown = sorted(set(names) - available)
    if unknown:
        typer.echo(
            f"ERROR: no canister named {', '.join(unknown)}; "
            f"available: {', '.join(sorted(available))}",
            err=True,
        )
        return None
    return [p for p in canister_paths if p.name in names]
