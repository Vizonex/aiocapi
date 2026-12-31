"""
Aiocapi
-------

An unoffical way to expose asyncio to lower level code.
"""

import os
import shutil

from ._aiocapi import (
    CancelledError,
    Future,
    InvalidStateError,
    Task,
    iscoroutine,
)

__version__ = "0.1.2"

# We import duplicates of asyncio purely for validation purposes.
# really you just need get_include if your dealing with 
# compilations.
__all__ = (
    "CancelledError",
    "Future",
    "InvalidStateError",
    "Task",
    "copy_headers",
    "get_include",
    "iscoroutine",
    "isfuture"
)

# Inspired by numpy.

def get_include() -> str:
    """Obtains include path of aiocapi's header file
    useful for building and compiling projects.

    ::

        from setuptools import Extension, setup
        import aiocapi
        ...
        setup(
            Extension('extension_name', ...
                include_dirs=[aiocapi.get_include()])
        )
        ...

    """
    return os.path.dirname(__file__)

# This added addtional feature was included
# because sometimes people don't like the idea
# of there being a full blown build-system requirement
# when for example: you have a pure-python implementation
# with your libraries. A simple syncing script to your
# sources should do the trick. It is based off a problem
# that came around with aiohttp.
# SEE: https://github.com/aio-libs/aiohttp/pull/13824

def _dup_header(out_dir: os.PathLike[str] | str, filename: str): 
    # from a security standpoint, copyfile is better suited for workflows.
    shutil.copyfile(
        os.path.join(get_include(), filename), 
        os.path.join(out_dir, filename)
    )

def _dup_header_with_rename(out_dir: os.PathLike[str] | str, filename: str, new_name:str): 
    # from a security standpoint, copyfile is better suited for workflows.
    shutil.copyfile(
        os.path.join(get_include(), filename), 
        os.path.join(out_dir, new_name)
    )

def copy_headers(out_dir: os.PathLike[str] | str, cython: bool | str = False):
    """
    Provides a secondary way to compile the scripts.
    Use this if you are unformfortable with :func:`get_include`
    directly or don't feel like adding `aiocapi` to 
    `build-system.requires` list in your `pyproject.toml` 
    configuration.

    ::

        # example: tools/copy_aiocapi_headers.py
        from aiocapi import copy_headers


        copy_headers("src/my_library")


    :param out_dir: output directory to store given sources
    :param cython: copies __init__.pyx and renames to a target name.
        (Recommendation would be to name it `_aiocapi.pyx` to prevent 
        confusing compiler situations)

    TIP: Remeber to run `copy_headers` whenever aiocapi comes out 
        with a new release. Using this function vs :func:`get_include`
        is a lot trickier to setup with your projects so make sure you 
        know exactly what you are doing before using it. 
        
        If you are making a cython project with the `copy_headers` technique, 
        you will need to remeber what the cimport name is based on the 
        `cython` argument you passed.

    """

    _dup_header(out_dir, "aiocapi.h")
    _dup_header(out_dir, "aiocapi_types.h")
    if cython:
        if not isinstance(cython, str):
            _dup_header_with_rename(out_dir, "__init__.pxd", "_aiocapi.pxd")
        else:
            _dup_header_with_rename(out_dir, "__init__.pxd", cython)
