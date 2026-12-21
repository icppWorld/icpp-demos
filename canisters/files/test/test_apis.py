"""Test canister APIs

First deploy the canister, then run:

$ pytest --network=[local/ic] test_apis.py

"""

# pylint: disable=missing-function-docstring, unused-import, unused-argument, wildcard-import, unused-wildcard-import, line-too-long

import os
import re
import subprocess
import sys
from pathlib import Path
from typing import Dict
import pytest
from icpp.smoketest import (
    IDENTITY_ENV_VAR,
    call_canister_api,
    dict_to_candid_text,
    flatten_candid_text,
)

# Path to the icp.yaml file
ICP_YAML_PATH = Path(__file__).parent / "../icp.yaml"

# Canister in the icp.yaml file we want to test
CANISTER_NAME = "files"


@pytest.mark.run_after_upgrade
def test__health(identity_anonymous: Dict[str, str], network: str) -> None:
    response = call_canister_api(
        icp_yaml_path=ICP_YAML_PATH,
        canister_name=CANISTER_NAME,
        canister_method="health",
        canister_argument="()",
        network=network,
        timeout_seconds=10,
    )
    expected_response = "(variant { Ok = record { status_code = 200 : nat16 } })"
    assert response == expected_response


def test__write_read_during_query(network: str) -> None:
    response = call_canister_api(
        icp_yaml_path=ICP_YAML_PATH,
        canister_name=CANISTER_NAME,
        canister_method="write_read_during_query",
        canister_argument="()",
        network=network,
    )
    expected_response = '( variant { Ok = record { data = vec { "Hello "; "from the "; "internal data file!" }; header = "_data_"; } }, )'
    assert flatten_candid_text(response) == expected_response


# the file still does not exist after a query
# def test__file_download_chunk_1(network: str) -> None:
#     response = call_canister_api(
#         icp_yaml_path=ICP_YAML_PATH,
#         canister_name=CANISTER_NAME,
#         canister_method="file_download_chunk",
#         canister_argument='(record { filename="internal_data_file"; chunksize=2000000 : nat64; offset=0 : nat64 })',
#         network=network,
#     )
#     expected_response = '(variant { Err = variant { Other = "file_download_chunk: ERROR: failed to open ifstream for file internal_data_file" } })'
#     assert flatten_candid_text(response) == expected_response


def test__write_read_during_update(network: str) -> None:
    response = call_canister_api(
        icp_yaml_path=ICP_YAML_PATH,
        canister_name=CANISTER_NAME,
        canister_method="write_read_during_update",
        canister_argument="()",
        network=network,
    )
    expected_response = '( variant { Ok = record { data = vec { "Hello "; "from the "; "internal data file!" }; header = "_data_"; } }, )'
    assert flatten_candid_text(response) == expected_response


@pytest.mark.run_after_upgrade
def test__file_download_chunk_2(network: str) -> None:
    response = call_canister_api(
        icp_yaml_path=ICP_YAML_PATH,
        canister_name=CANISTER_NAME,
        canister_method="file_download_chunk",
        canister_argument='(record { filename="internal_data_file"; chunksize=2000000 : nat64; offset=0 : nat64 })',
        network=network,
    )
    expected_response = r'( variant { Ok = record { done = true; chunk = blob "\5f\64\61\74\61\5f\06\00\00\00\48\65\6c\6c\6f\20\09\00\00\00\66\72\6f\6d\20\74\68\65\20\13\00\00\00\69\6e\74\65\72\6e\61\6c\20\64\61\74\61\20\66\69\6c\65\21"; offset = 0 : nat64; filesize = 52 : nat64; chunksize = 52 : nat64; } }, )'
    assert flatten_candid_text(response) == expected_response


@pytest.mark.run_after_upgrade
def test__file_download_chunk_0_to_9(network: str) -> None:
    response = call_canister_api(
        icp_yaml_path=ICP_YAML_PATH,
        canister_name=CANISTER_NAME,
        canister_method="file_download_chunk",
        canister_argument='(record { filename="internal_data_file"; chunksize=10 : nat64; offset=0 : nat64 })',
        network=network,
    )
    expected_response = r'( variant { Ok = record { done = false; chunk = blob "\5f\64\61\74\61\5f\06\00\00\00"; offset = 0 : nat64; filesize = 52 : nat64; chunksize = 10 : nat64; } }, )'
    assert flatten_candid_text(response) == expected_response


@pytest.mark.run_after_upgrade
def test__file_download_chunk_10_to_19(network: str) -> None:
    response = call_canister_api(
        icp_yaml_path=ICP_YAML_PATH,
        canister_name=CANISTER_NAME,
        canister_method="file_download_chunk",
        canister_argument='(record { filename="internal_data_file"; chunksize=10 : nat64; offset=10 : nat64 })',
        network=network,
    )
    expected_response = r'( variant { Ok = record { done = false; chunk = blob "\48\65\6c\6c\6f\20\09\00\00\00"; offset = 10 : nat64; filesize = 52 : nat64; chunksize = 10 : nat64; } }, )'
    assert flatten_candid_text(response) == expected_response


@pytest.mark.run_after_upgrade
def test__file_download_chunk_last_10(network: str) -> None:
    response = call_canister_api(
        icp_yaml_path=ICP_YAML_PATH,
        canister_name=CANISTER_NAME,
        canister_method="file_download_chunk",
        canister_argument='(record { filename="internal_data_file"; chunksize=10 : nat64; offset=42 : nat64 })',
        network=network,
    )
    expected_response = r'( variant { Ok = record { done = true; chunk = blob "data file!"; offset = 42 : nat64; filesize = 52 : nat64; chunksize = 10 : nat64; } }, )'
    assert flatten_candid_text(response) == expected_response


@pytest.mark.run_after_upgrade
def test__upgrade_history(network: str, principal: str) -> None:
    # canister_pre_upgrade & canister_post_upgrade each count their runs.
    # Before an upgrade both are 0; after each upgrade both went up by one.
    response = call_canister_api(
        icp_yaml_path=ICP_YAML_PATH,
        canister_name=CANISTER_NAME,
        canister_method="upgrade_history",
        network=network,
    )
    pre = re.search(r"pre_upgrade_count = (\d+) : nat64", response)
    post = re.search(r"post_upgrade_count = (\d+) : nat64", response)
    caller = re.search(r'last_pre_upgrade_caller = "([^"]*)"', response)
    assert pre and post and caller, response
    assert pre.group(1) == post.group(1)
    if int(pre.group(1)) > 0:
        # The identity that upgraded the canister called canister_pre_upgrade
        assert caller.group(1) == principal


def test__file_upload_chunk_not_controller(
    network: str, identity_anonymous: Dict[str, str]
) -> None:
    # It writes into the canister's memory, so a caller that is not a
    # controller is refused
    response = call_canister_api(
        icp_yaml_path=ICP_YAML_PATH,
        canister_name=CANISTER_NAME,
        canister_method="file_upload_chunk",
        canister_argument=(
            '(record { filename = "x"; chunk = vec {}; '
            "chunksize = 0 : nat64; offset = 0 : nat64 })"
        ),
        network=network,
    )
    assert "only a controller may call it" in response


def test__file_upload_chunk_two_chunks(
    network: str, identity_default: Dict[str, str]
) -> None:
    # An upload in two chunks keeps both: the second chunk is written after
    # the first, without emptying the file
    for chunk, offset, filesize in (("abc", 0, 3), ("def", 3, 6)):
        response = call_canister_api(
            icp_yaml_path=ICP_YAML_PATH,
            canister_name=CANISTER_NAME,
            canister_method="file_upload_chunk",
            canister_argument=(
                f'(record {{ filename = "two_chunks.bin"; chunk = blob "{chunk}"; '
                f"chunksize = 3 : nat64; offset = {offset} : nat64 }})"
            ),
            network=network,
        )
        assert f"filesize = {filesize} : nat64" in response, response

    response = call_canister_api(
        icp_yaml_path=ICP_YAML_PATH,
        canister_name=CANISTER_NAME,
        canister_method="file_download_chunk",
        canister_argument='(record { filename = "two_chunks.bin"; chunksize = 6 : nat64; offset = 0 : nat64 })',
        network=network,
    )
    expected_response = '( variant { Ok = record { done = true; chunk = blob "abcdef"; offset = 0 : nat64; filesize = 6 : nat64; chunksize = 6 : nat64; } }, )'
    assert flatten_candid_text(response) == expected_response


def test__file_upload_chunk_missing_file(
    network: str, identity_default: Dict[str, str]
) -> None:
    # A first chunk at an offset creates the file, with zeros before it. A fixed
    # name, so repeated runs don't add files to the canister, which can't delete
    # them. Only the first run on a canister finds the file missing; a later run
    # writes the same bytes into it again
    filename = "gap.bin"
    response = call_canister_api(
        icp_yaml_path=ICP_YAML_PATH,
        canister_name=CANISTER_NAME,
        canister_method="file_upload_chunk",
        canister_argument=(
            f'(record {{ filename = "{filename}"; chunk = blob "def"; '
            "chunksize = 3 : nat64; offset = 3 : nat64 })"
        ),
        network=network,
    )
    assert "filesize = 6 : nat64" in response, response

    response = call_canister_api(
        icp_yaml_path=ICP_YAML_PATH,
        canister_name=CANISTER_NAME,
        canister_method="file_download_chunk",
        canister_argument=f'(record {{ filename = "{filename}"; chunksize = 6 : nat64; offset = 0 : nat64 }})',
        network=network,
    )
    expected_response = r'( variant { Ok = record { done = true; chunk = blob "\00\00\00\64\65\66"; offset = 0 : nat64; filesize = 6 : nat64; chunksize = 6 : nat64; } }, )'
    assert flatten_candid_text(response) == expected_response


def _upload(
    network: str, filename: str, chunk: str, chunksize: int, offset: int
) -> str:
    return call_canister_api(
        icp_yaml_path=ICP_YAML_PATH,
        canister_name=CANISTER_NAME,
        canister_method="file_upload_chunk",
        canister_argument=(
            f'(record {{ filename = "{filename}"; chunk = blob "{chunk}"; '
            f"chunksize = {chunksize} : nat64; offset = {offset} : nat64 }})"
        ),
        network=network,
    )


def _download(network: str, filename: str, chunksize: int, offset: int) -> str:
    return flatten_candid_text(
        call_canister_api(
            icp_yaml_path=ICP_YAML_PATH,
            canister_name=CANISTER_NAME,
            canister_method="file_download_chunk",
            canister_argument=(
                f'(record {{ filename = "{filename}"; '
                f"chunksize = {chunksize} : nat64; offset = {offset} : nat64 }})"
            ),
            network=network,
        )
    )


def test__file_download_chunk_huge_chunksize(
    network: str, identity_default: Dict[str, str]
) -> None:
    # A fixed name: the first upload at offset 0 starts it anew on every run
    filename = "huge.bin"
    response = _upload(network, filename, "abcdefghij", 10, 0)
    assert "filesize = 10 : nat64" in response, response

    # Anyone can call this query: a huge chunksize is clamped to the bytes left
    # in the file, instead of trapping. 18446744073709551615 is the largest nat64
    response = _download(network, filename, 18446744073709551615, 4)
    expected_response = '( variant { Ok = record { done = true; chunk = blob "efghij"; offset = 4 : nat64; filesize = 10 : nat64; chunksize = 6 : nat64; } }, )'
    assert response == expected_response

    # A chunksize of 0 before the end of the file is refused: a client that
    # asks for the next chunk would never be done
    response = _download(network, filename, 0, 0)
    assert "ERROR: chunksize is 0" in response, response

    # An offset past the end of the file returns no bytes
    response = _download(network, filename, 10, 18446744073709551615)
    assert 'chunk = blob ""' in response, response
    assert "done = true" in response, response


def test__file_upload_chunk_refused(
    network: str, identity_default: Dict[str, str]
) -> None:
    # A fixed name: the first upload at offset 0 starts it anew on every run
    filename = "refused.bin"
    response = _upload(network, filename, "abc", 3, 0)
    assert "filesize = 3 : nat64" in response, response

    # A chunksize that is not the length of the chunk is refused
    response = _upload(network, filename, "xyz", 4, 0)
    assert "is not the length of the chunk" in response, response

    # A chunk that would end past the largest file size (4 GiB) is refused
    response = _upload(network, filename, "xyz", 3, 4294967294)
    assert "past the largest file size" in response, response

    # The name of the temporary file is refused
    response = _upload(network, ".file_upload_chunk.tmp", "xyz", 3, 0)
    assert "is reserved" in response, response

    # A NUL in a filename is refused: the filesystem would see the name before it
    response = _upload(network, r".file_upload_chunk.tmp\00x", "xyz", 3, 0)
    assert "may not contain a NUL character" in response, response

    # They all left the file as it was
    response = _download(network, filename, 10, 0)
    assert 'chunk = blob "abc"' in response, response


def test__file_upload_chunk_rewrite(
    network: str, identity_default: Dict[str, str]
) -> None:
    # Offset 0 starts the file anew: the new content replaces the old one
    filename = "rewrite.bin"
    for chunk, filesize in (("abcdef", 6), ("xy", 2)):
        response = _upload(network, filename, chunk, len(chunk), 0)
        assert f"filesize = {filesize} : nat64" in response, response

    response = _download(network, filename, 10, 0)
    assert 'chunk = blob "xy"' in response, response
    assert "filesize = 2 : nat64" in response, response


def _run_script(
    script: str, *args: str, network: str, identity: str
) -> "subprocess.CompletedProcess[str]":
    """Runs scripts/<script>.py from the canister's folder, as the test identity"""
    return subprocess.run(
        [sys.executable, "-m", f"scripts.{script}", "--network", network, *args],
        cwd=Path(__file__).parent.parent,
        env={**os.environ, IDENTITY_ENV_VAR: identity},
        capture_output=True,
        text=True,
        check=False,
        timeout=300,
    )


def test__scripts_upload_download(network: str, identity: str, tmp_path: Path) -> None:
    # In chunks, with a last one that is smaller than the others
    content = bytes(range(256)) * 10
    source = tmp_path / "source.bin"
    source.write_bytes(content)
    # A fixed name: the upload starts it anew on every run
    filename = "scripts.bin"
    result = _run_script(
        "upload",
        "--chunksize=1000",
        f"--canister-filename={filename}",
        str(source),
        network=network,
        identity=identity,
    )
    assert result.returncode == 0, result.stdout + result.stderr

    # A second download replaces the local file
    target = tmp_path / "target.bin"
    for _ in range(2):
        result = _run_script(
            "download",
            "--chunksize=1000",
            f"--local-filename={target}",
            filename,
            network=network,
            identity=identity,
        )
        assert result.returncode == 0, result.stdout + result.stderr
        assert target.read_bytes() == content

    # A failed download leaves the local file as it was
    result = _run_script(
        "download",
        f"--local-filename={target}",
        "no_such_file.bin",
        network=network,
        identity=identity,
    )
    assert result.returncode == 1, result.stdout + result.stderr
    assert "Something went wrong" in result.stdout, result.stdout + result.stderr
    assert target.read_bytes() == content


def test__scripts_upload_empty_file(
    network: str, identity: str, tmp_path: Path
) -> None:
    # The upload of an empty file replaces the file in the canister, too
    filename = "scripts_empty.bin"
    response = _upload(network, filename, "abc", 3, 0)
    assert "filesize = 3 : nat64" in response, response

    source = tmp_path / "source.bin"
    source.write_bytes(b"")
    result = _run_script(
        "upload",
        f"--canister-filename={filename}",
        str(source),
        network=network,
        identity=identity,
    )
    assert result.returncode == 0, result.stdout + result.stderr

    target = tmp_path / "target.bin"
    result = _run_script(
        "download",
        f"--local-filename={target}",
        filename,
        network=network,
        identity=identity,
    )
    assert result.returncode == 0, result.stdout + result.stderr
    assert target.read_bytes() == b""


@pytest.mark.parametrize("script", ["upload", "download"])
@pytest.mark.parametrize("chunksize", ["0", "-5"])
def test__scripts_chunksize_refused(
    network: str, identity: str, script: str, chunksize: str
) -> None:
    result = _run_script(
        script, f"--chunksize={chunksize}", "x", network=network, identity=identity
    )
    assert result.returncode == 2, result.stdout + result.stderr
    assert f"must be 1 or more, not {chunksize}" in result.stderr, result.stderr
