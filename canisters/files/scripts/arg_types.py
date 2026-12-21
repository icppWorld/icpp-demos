"""Argument types shared by the command line parsers of the scripts."""

import argparse


def positive_int(text: str) -> int:
    """An argparse type: an integer of 1 or more"""
    value = int(text)
    if value < 1:
        raise argparse.ArgumentTypeError(f"must be 1 or more, not {value}")
    return value
