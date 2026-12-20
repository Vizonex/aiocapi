import re
from pathlib import Path

import rich
import urllib3
from tempita import Template
from typer import Exit, Typer

# inspiration for this tool comes from cherry-picker
DEFAULT_USER_AGENT = "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/143.0.0.0 Safari/537.36"

# Used for downloading out older and newer versions of scripts as reference materials.
CPYTHON_ASYNCIO_C_MODULE = "https://raw.githubusercontent.com/python/cpython/refs/heads/3.{}/Modules/_asynciomodule.c"

VERSION_RE = re.compile(r"3\.([0-9]+)")

app = Typer()

COMPAT_SCRIPT = "https://raw.githubusercontent.com/python/pythoncapi-compat/refs/heads/main/pythoncapi_compat.h"

AIOCAPI_PATH = Path(__file__).parent.parent
LIB_PATH = AIOCAPI_PATH / "src" / "aiocapi" / "lib"
REFS_PATH = AIOCAPI_PATH / "refs"

# Making as many tips as possible in the generated header file
# that get removed later are accomadations including for those 
# with disabilities or are confused or are newer as to what is 
# happening and what needs to be done. 
#
# This is why you see many print statements through the whole
# tooling itself, it's meant to guide the maintainers and users
# who want to contribute.

TEMPLATE = Template(
    """
#ifndef __FUTURE_3{{version}}_H__
#define __FUTURE_3{{version}}_H__

/* Any comment with this format -> // needs removal when you 
 * are finished Look at other finished future_*.h headers if you are confused. */


#include <Python.h>
// Uncomment this when your done making your edits. It's the only
// Things that need keeping...
// This is incase you are writing from a different python version.
// #if (PY_MAJOR_VERSION == 3 && PY_MINOR_VERSION == {{version}})
//     #define CPYTHON_ASYNCIO_3{{version}}
// #endif

/* Isolate to specific target version */
// #ifdef CPYTHON_ASYNCIO_3{{version}}

#ifdef __cplusplus
extern "C" {
#endif

#include "state.h"
#include "pythoncapi_compat.h"

// Remeber to fill in the rest and cleanup this and other commnets.
// Another Important Tip: Use the mod_state pointer whever possible as a 
// speedboost. Missing or Undefined items can be redefined. Delete this commnet
// When the job is complete...

/***************************************************************************
 * Struct Definiations and Fields                                          *
 ***************************************************************************/

// fill these items in based on what is shown in refs/asyncio_3{{version}}.h
// Same with functions if you need help look at the other headers
// As reference materials for figuring out how to bind scripts to here.

typedef struct {
    /* ... */
} FutureObj;

typedef struct {
    /* ... */
} TaskObj;


/***************************************************************************
 *  FUNCTIONS                                                              *
 ***************************************************************************/

// functions go here


#ifdef __cplusplus
}
#endif

/* Remeber to uncomment this too. */
// #endif /* CPYTHON_ASYNCIO_3{{version}} */

#endif /* __FUTURE_3{{version}}_H__ */
"""
)

def create_directoy_if_needed(version: int):
    print("[...] Checking for the existinace of header files")
    future_h = LIB_PATH / f"future_3{version}.h"
    if future_h.exists():
        print(f"[+] aiocapi/lib/{future_h.name} exists skipping creation")
        return
    print(f"[...] creating aiocapi/lib/{future_h.name}")
    print("[TIP] Remember that once generated it **should not be undone!**")
    print("Edits should be made by you by hand or with the help of an AI assistant.")

    future_h.write_text(TEMPLATE.substitute(version=str(version)))

def download_version(version: int):
    """Downloads _asynciomodule.c as reference materials
    it will use the .refs directory to store scripts
    under the name .refs/asyncio_{version}.c
    """
    if not REFS_PATH.exists():
        REFS_PATH.mkdir()
    print("[...] Downloading")

    # Write a notice at the top that this is not ours and where it originally came from.
    with (REFS_PATH / f"asyncio_3{version}.c").open("wb") as w:
        url = f"https://github.com/python/cpython/blob/3.{version}/Modules/_asynciomodule.c"

        w.write(f"// NOTE: This script is from {url}\n".encode())
        w.write(b"// it is to be kept around as reference material until everything needed has been moved.\n")
        w.write(b"// DO NOT DELETE UNLESS YOU ARE 100% SURE you got everything needed!!!\n")
        w.write(urllib3.request(
            "GET", CPYTHON_ASYNCIO_C_MODULE.format(version), headers={"User-Agent": DEFAULT_USER_AGENT}
        ).data)
    
    rich.print("[[green]TIP[/]] Remeber that it's ok to keep copies and upload them to github. It helps maintainers"
    " with the moving process of new python versions are being introduced...")


@app.command()
def update_capi():
    """Updates pythoncapi_compat.h script so that you don't have to."""
    rich.print("[[yellow]...[/]] updating pythoncapi-compat script")
    (LIB_PATH / "pythoncapi_compat.h").write_bytes(
        urllib3.request(
            "GET", COMPAT_SCRIPT, headers={"User-Agent": DEFAULT_USER_AGENT}
        ).data
    )
    rich.print(
        "[[green]+[/]] done! Remember to update your commit and "
        "test to ensure everything runs correctly."
    )


@app.command()
def download(version: str) -> None:
    """
    Downloads a target python version and creates a temporary
    space to work with the files as well as a header file (if non-existant)
    """
    version_match = VERSION_RE.match(version)
    if not version_match:
        print(f"[-] {version} is not a python version")
        raise Exit(-1)
    version_minor = int(version_match.group(1))

    create_directoy_if_needed(version_minor)

    if version_minor < 11:
        rich.print(
            "[white on red][WARNING][/] Version you need must be hunted for in the deadsnake repos"
        )
        rich.print(f"[[blue]VISIT ->[/]] https://github.com/deadsnakes/py3.{version_minor} and look for _asynciomodule.c")
        return
    download_version(version_minor)

if __name__ == "__main__":
    app()
