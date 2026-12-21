"""Import command line arguments for the scripts."""

import argparse
from .arg_types import positive_int


def parse_args() -> argparse.Namespace:
    """Returns the command line arguments"""
    parser = argparse.ArgumentParser(description="Download a file")
    parser.add_argument(
        "canister-filename",
        type=str,
        help="Canister filename to download",
    )
    parser.add_argument(
        "--local-filename",
        type=str,
        default=None,
        help="Local filename. Defaults to canister filename",
    )
    parser.add_argument(
        "--network",
        type=str,
        default="local",
        help="Network: ic or local",
    )
    parser.add_argument(
        "--canister",
        type=str,
        default="files",
        help="canister name in icp.yaml",
    )
    parser.add_argument(
        "--canister-id",
        type=str,
        default="",
        help="canister-id from canister_ids.json; Overrules --canister",
    )
    parser.add_argument(
        "--candid",
        type=str,
        default="src/files.did",
        help="canister's candid file",
    )
    parser.add_argument(
        "--chunksize",
        type=positive_int,
        default=2000000,
        help="Chunk Size used during file download, in bytes; 1 or more",
    )

    args = parser.parse_args()
    return args
