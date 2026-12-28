"""aiocapi maintainer tooling.

Hybrid model:
  - aiocapi.h (AioCAPI) is the source of truth for *names and signatures*
  - this tool generates stubs, capsule table wiring, and status checklists
  - real function bodies are written by hand per Python version

Commands:
  download 3.12             fetch refs + create future_312.h skeleton
  scaffold 3.12             (re)emit function stubs from the capsule into the header
  gen-table 3.12            print / write AioCAPI initializer wiring
  status [3.12]             show which capsule slots look implemented
  update-capi               refresh pythoncapi_compat.h
  gen-capsule-code 3.12     Final cherry on top.
"""

# Diclosure: AI attepted to write a better version of the script that was
# previously written by me. AI said my current script may not be good enough
# so I suggested trying to make the funcitons co-exist to make my job a bit less
# of a mess and a pain since I knew before starting this project that this would
# be an overwhelming leanring curve. This was the result.
# I went it and tweaked a few things. It also wanted me to seperate out
# each C-API into a header file for each (I would assume it probably) has
# a purpose.

# My personal touches were

# - casting object like _Future_CAST for helping make the code
#   less messy as well as easier to maintain. Casting objects
#   can be the most confusing chore of them all if not done right.
#
# - cleaning & linting the script with ruff
#
# - enums like fut_state added to each version unless it's not used
#   (example: 3.9 just delete it if this is you).
#
# - Borrowed asyncio function implementations are also my own additions.

from __future__ import annotations

import os
import re
import shutil
from dataclasses import dataclass
from pathlib import Path

import rich
import urllib3
from tempita import Template
from typer import Argument, Exit, Option, Typer

# ---------------------------------------------------------------------------
# Paths / constants
# ---------------------------------------------------------------------------

DEFAULT_USER_AGENT = (
    "Mozilla/5.0 (Windows NT 10.0; Win64; x64) "
    "AppleWebKit/537.36 (KHTML, like Gecko) "
    "Chrome/143.0.0.0 Safari/537.36"
)

CPYTHON_ASYNCIO_C_MODULE = "https://raw.githubusercontent.com/python/cpython/refs/heads/3.{}/Modules/_asynciomodule.c"
COMPAT_SCRIPT = "https://raw.githubusercontent.com/python/pythoncapi-compat/refs/heads/main/pythoncapi_compat.h"

VERSION_RE = re.compile(r"3\.([0-9]+)")

app = Typer(help="aiocapi: fetch refs, scaffold capsule stubs, check status")

AIOCAPI_PATH = Path(__file__).parent.parent
LIB_PATH = AIOCAPI_PATH / "src" / "aiocapi" / "lib"
REFS_PATH = AIOCAPI_PATH / "refs"
AIOCAPI_H = AIOCAPI_PATH / "src" / "aiocapi" / "aiocapi.h"

# Marker block the generator owns (safe to re-run scaffold)
STUBS_BEGIN = "/* AIOCAPI_GENERATED_STUBS_BEGIN */"
STUBS_END = "/* AIOCAPI_GENERATED_STUBS_END */"

# Rough signal that a body is still a stub
TODO_MARKERS = ("TODO(aiocapi)",)

# MARK: NOTIMPLEMENTED UNTIL ({this_version}) passes the smell test.
PASS_MARKERS = ("MARK: NOTIMPLEMENTED UNTIL",)

# ---------------------------------------------------------------------------
# Capsule parsing (aiocapi.h is source of truth)
# ---------------------------------------------------------------------------


@dataclass(frozen=True)
class CapsuleSlot:
    """One function-pointer field from struct _aio_capi."""

    name: str
    return_type: str
    params: str  # inside the parens, e.g. "PyObject* self, PyObject* result"

    @property
    def c_signature(self) -> str:
        return f"{self.return_type} {self.name}({self.params})"

    def impl_name(self, version: int) -> str:
        # aiocapi_311_Future_SetResult
        return f"aiocapi_3{version}_{self.name}"


# Matches:  int (*Future_SetResult)(PyObject* self, PyObject* result);
# and multi-line Task_New(...) forms.
_SLOT_RE = re.compile(
    r"""
    (?P<ret>[A-Za-z_][\w\s\*]*?)\s*   # return type
    \(\s*\*\s*(?P<name>[A-Za-z_]\w*)\s*\)\s*  # (*Name)
    \((?P<params>.*?)\)\s*;           # (params);
    """,
    re.VERBOSE | re.DOTALL,
)


def parse_capsule_slots(header_text: str) -> list[CapsuleSlot]:
    """Extract function-pointer slots from struct _aio_capi."""
    # Limit to the struct body so we don't pick up unrelated prototypes later.
    m = re.search(
        r"struct\s+_aio_capi\s*\{(?P<body>.*?)\}\s*;",
        header_text,
        re.DOTALL,
    )
    if not m:
        raise ValueError("could not find 'struct _aio_capi { ... };' in aiocapi.h")

    body = m.group("body")
    slots: list[CapsuleSlot] = []
    for match in _SLOT_RE.finditer(body):
        ret = re.sub(r"\s+", " ", match.group("ret")).strip()
        name = match.group("name").strip()
        params = re.sub(r"\s+", " ", match.group("params")).strip()
        # Skip non-API noise if any
        if name in {"AioCAPI"}:
            continue
        slots.append(CapsuleSlot(name=name, return_type=ret, params=params))
    return slots


def load_capsule_slots() -> list[CapsuleSlot]:
    if not AIOCAPI_H.is_file():
        rich.print(f"[red][-][/] missing capsule header: {AIOCAPI_H}")
        raise Exit(1)
    slots = parse_capsule_slots(AIOCAPI_H.read_text(encoding="utf-8"))
    if not slots:
        rich.print("[red][-][/] no function-pointer slots parsed from aiocapi.h")
        raise Exit(1)
    return slots


def parse_version(version: str) -> int:
    match = VERSION_RE.match(version)
    if not match:
        rich.print(f"[red][-][/] {version!r} is not a python version like 3.12")
        raise Exit(1)
    return int(match.group(1))


def future_header_path(version: int) -> Path:
    return LIB_PATH / f"future_3{version}.h"


# ---------------------------------------------------------------------------
# Stub / table generation
# ---------------------------------------------------------------------------


def default_return_expr(return_type: str) -> str:
    rt = return_type.replace(" ", "")
    if rt == "int":
        return "-1"
    if "*" in rt:
        return "NULL"
    return "0"


def render_stub_function(slot: CapsuleSlot, version: int) -> str:
    """One hand-fillable stub. Generator owns the signature; human owns the body."""
    impl = slot.impl_name(version)
    ret = default_return_expr(slot.return_type)
    return f"""\
static {slot.return_type}
{impl}({slot.params})
{{
    /* TODO(aiocapi): implement {slot.name} for CPython 3.{version}
     *
     * Preferred order:
     *   1) direct field access on FutureObj/TaskObj when safe (getters/state)
     *   2) Python method fallback for tricky mutators (set_result, callbacks)
     *   3) full re-implementation once behaviour matches tests
     *
     * Capsule slot: AioCAPI.{slot.name}
     */
    PyErr_SetString(PyExc_NotImplementedError,
                    "{impl} is not implemented yet");
    return {ret};
}}
"""


def render_stubs_block(slots: list[CapsuleSlot], version: int) -> str:
    parts = [
        STUBS_BEGIN,
        f"/* Auto-generated from {AIOCAPI_H.relative_to(AIOCAPI_PATH).as_posix()} */",
        f"/* Re-run: python tools/fetch.py scaffold 3.{version} */",
        "/* Do not remove the BEGIN/END markers; bodies between them are yours. */",
        "",
    ]
    for slot in slots:
        parts.append(render_stub_function(slot, version))
    parts.append(STUBS_END)
    return "\n".join(parts)


def render_capi_table(slots: list[CapsuleSlot], version: int) -> str:
    """C snippet: fill function pointers for this version."""
    lines = [
        f"/* AioCAPI table wiring for 3.{version} */",
        "/* Generated from aiocapi.h — paste into your module init / version unit */",
        "static AioCAPI aiocapi_api = {",
        "    /* Types & exceptions: fill at runtime from _asyncio */",
        "    .Future_Type = NULL,",
        "    .Task_Type = NULL,",
        "    .Exc_CancelledError = NULL,",
        "    .Exc_InvalidStateError = NULL,",
        "",
    ]
    for slot in slots:
        lines.append(f"    .{slot.name} = {slot.impl_name(version)},")
    lines.append("};")
    lines.append("")
    return "\n".join(lines)



HEADER_TEMPLATE = Template(
    """\
#ifndef __FUTURE_3{{version}}_H__
#define __FUTURE_3{{version}}_H__

/* Scaffold for CPython 3.{{version}}
 *
 * Workflow:
 *   1. python tools/fetch.py download 3.{{version}}
 *   2. Copy FutureObj/TaskObj layout from refs/asyncio_3{{version}}.c
 *      (or from tools/types.h) into the structs below.
 *   3. python tools/fetch.py scaffold 3.{{version}}
 *      -> fills generated stubs from aiocapi.h
 *   4. Implement stub bodies (remove NotImplementedError paths).
 *   5. python tools/fetch.py status 3.{{version}}
 *   6. python tools/fetch.py gen-capsule-code 3.{{version}}
 *
 * Capsule source of truth: src/aiocapi/aiocapi.h
 */

#include <Python.h>

#if (PY_MAJOR_VERSION == 3 && PY_MINOR_VERSION == {{version}})
#  define CPYTHON_ASYNCIO_3{{version}}
#endif

#ifdef CPYTHON_ASYNCIO_3{{version}}

#ifdef __cplusplus
extern "C" {
#endif

/* get the capsule for later, it's a special tool that we save for later... */
#include "../aiocapi.h"
#include "state.h"
#include "pythoncapi_compat.h"

/***************************************************************************
 * Struct definitions (fill from refs/asyncio_3{{version}}.c)
 ***************************************************************************/


typedef enum {
    STATE_PENDING,
    STATE_CANCELLED,
    STATE_FINISHED
} fut_state;

typedef struct {
    /* TODO: paste FutureObj fields for 3.{{version}} */
    PyObject_HEAD
} FutureObj;

typedef struct {
    /* TODO: paste TaskObj fields for 3.{{version}} */
    PyObject_HEAD
} TaskObj;

#define _Future_CAST(op) _Py_CAST(FutureObj*, (op))
#define _Task_CAST(op) _Py_CAST(TaskObj*, (op))

/***************************************************************************
 * Borrowed asyncio function implementations                               *
 ***************************************************************************/

// All versions of python versions supported will 
// usually have an equivent of this laying around...
// Will keep it here to remain accurate to each of the  
// _asynciomodule.c scripts extracted.
// Anything else that is needed should be added in by hand 
// or with AI assistance.

static inline int
future_is_alive(FutureObj *fut)
{
    return fut->fut_loop != NULL;
}

static inline int
future_ensure_alive(FutureObj *fut)
{
    if (!future_is_alive(fut)) {
        PyErr_SetString(PyExc_RuntimeError,
                        "Future object is not initialized.");
        return -1;
    }
    return 0;
}


#define ENSURE_FUTURE_ALIVE(state, fut, FAIL)                         \\
    do {                                                              \\
        assert(_Future_Check(state, fut) || _Task_Check(state, fut)); \\
        if (future_ensure_alive((FutureObj*)fut)) {                   \\
            return FAIL;                                              \\
        }                                                             \\
    } while(0);


/***************************************************************************
 * Capsule function implementations                                        *
 ***************************************************************************/

{{stubs}}

/***************************************************************************
 * Capsule Setup implementation                                            *
 ***************************************************************************/

// setup capsule here when finished.

#ifdef __cplusplus
}
#endif

#endif /* CPYTHON_ASYNCIO_3{{version}} */

#endif /* __FUTURE_3{{version}}_H__ */
"""
)


def build_new_header(version: int, slots: list[CapsuleSlot]) -> str:
    stubs = render_stubs_block(slots, version)
    return HEADER_TEMPLATE.substitute(version=str(version), stubs=stubs)


def replace_or_append_stubs(existing: str, stubs_block: str) -> str:
    """Update only the generated region so hand-written bodies can be preserved
    when the user re-scaffolds *after* editing — we only replace if the old
    region still looks like pure TODOs; otherwise we refuse.

    For safety on first versions: if BEGIN/END exist, replace the block entirely
    only when --force is used (handled by caller). Default: replace markers block.
    """
    if STUBS_BEGIN in existing and STUBS_END in existing:
        pattern = re.compile(
            re.escape(STUBS_BEGIN) + r".*?" + re.escape(STUBS_END),
            re.DOTALL,
        )
        return pattern.sub(lambda _: stubs_block, existing, count=1)

    # Old template: "// functions go here"
    if "// functions go here" in existing:
        return existing.replace("// functions go here", stubs_block, 1)

    # Append before final #endif of the file
    return existing.rstrip() + "\n\n" + stubs_block + "\n"


def slot_implemented_in_text(text: str, slot: CapsuleSlot, version: int) -> bool:
    impl = slot.impl_name(version)
    if impl not in text:
        return False
    # NOTE: AI had it at 800, set it to 200 because
    # if the default comments were deleted it means
    # it's been fully implemented. Comments should be
    # left untouched if somehting is left partially
    # or unimplemented at all...
    idx = text.find(impl)
    window = text[idx : idx + 200]
    lower = window.lower()

    # pass if function isn't implemented until a later verison
    # of python.
    for marker in PASS_MARKERS:
        if marker.lower() in lower:
            return True

    for marker in TODO_MARKERS:
        if marker.lower() in lower:
            return False

    # Heuristic: must contain a return that isn't only the stub path —
    # if NotImplementedError is gone, treat as implemented.
    return "NotImplementedError" not in window


# ---------------------------------------------------------------------------
# Existing download helpers (kept, slightly cleaned)
# ---------------------------------------------------------------------------


def create_header_if_needed(
    version: int, slots: list[CapsuleSlot] | None = None
) -> None:
    rich.print("[...] Checking for existing header files")
    future_h = future_header_path(version)
    if future_h.exists():
        rich.print(
            f"[green][+][/] {future_h.relative_to(AIOCAPI_PATH)} exists — skipping create"
        )
        rich.print("[dim]TIP[/] run: python tools/fetch.py scaffold 3.%d" % version)  # noqa: UP031
        return

    if slots is None:
        slots = load_capsule_slots()

    LIB_PATH.mkdir(parents=True, exist_ok=True)
    rich.print(f"[...] creating {future_h.relative_to(AIOCAPI_PATH)}")
    future_h.write_text(build_new_header(version, slots), encoding="utf-8")
    rich.print("[green][+][/] wrote scaffold with capsule stubs")
    rich.print("[dim]TIP[/] next: copy struct layouts from refs/, then implement stubs")


def download_version(version: int) -> None:
    """Download _asynciomodule.c into refs/asyncio_3{version}.c"""
    REFS_PATH.mkdir(parents=True, exist_ok=True)
    out = REFS_PATH / f"asyncio_3{version}.c"
    url_note = (
        f"https://github.com/python/cpython/blob/3.{version}/Modules/_asynciomodule.c"
    )
    rich.print(f"[...] Downloading 3.{version} _asynciomodule.c")

    data = urllib3.request(
        "GET",
        CPYTHON_ASYNCIO_C_MODULE.format(version),
        headers={"User-Agent": DEFAULT_USER_AGENT},
    ).data

    with out.open("wb") as w:
        w.write(f"// NOTE: This file is from {url_note}\n".encode())
        w.write(b"// Reference material for layouts and private helpers.\n")
        w.write(b"// DO NOT DELETE until this version's capsule impl is done.\n")
        w.write(data)

    rich.print(f"[green][+][/] wrote {out.relative_to(AIOCAPI_PATH)}")
    rich.print(
        "[dim]TIP[/] safe to commit refs/ — helps when adding new Python versions"
    )


CAPSULE_HEADER_TEMPLATE = Template(
    """
/* Copy and Pate the following code into src/aiocapi/future_3{{version}}.h*/
static void
_capsule_free(AioCAPI* capi)
{
    PyMem_Free(capi);
}

static void
_capsule_destructor(PyObject* o)
{
    AioCAPI* capi =
        (AioCAPI*)PyCapsule_GetPointer(o, AioCAPI_CAPSULE_NAME);
    _capsule_free(capi);
}

static PyObject*
new_capsule(mod_state* state) 
{
    AioCAPI* capi = (AioCAPI*)PyMem_Malloc(sizeof(AioCAPI));
    if (capi == NULL){
        PyErr_NoMemory();
        return NULL;
    }

    capi->state = ((void*)state);
    capi->version = AioCAPI_VERSION;

    /* Types & Exceptions */
    capi->Future_Type = state->FutureType;
    capi->Task_Type = state->TaskType;
    capi->Exc_CancelledError = state->CancelledError;
    capi->Exc_InvalidStateError = state->InvalidStateError;

    /* Functions */
{{setup_code}}

    PyObject* ret =
        PyCapsule_New(capi, AioCAPI_CAPSULE_NAME, _capsule_destructor);
    if (ret == NULL) {
        _capsule_free(capi);
    }
    return ret;
}
"""
)


def render_capsule_header_code(version: int, slots: list[CapsuleSlot]) -> str:
    """Generates a Capsule implementation to be added into the header file"""
    lines = []
    for slot in slots:
        lines.append(f"    capi->{slot.name} = {slot.impl_name(version)};\n")

    return CAPSULE_HEADER_TEMPLATE.substitute(
        setup_code="".join(lines), version=version
    )


# ---------------------------------------------------------------------------
# CLI
# ---------------------------------------------------------------------------


@app.command("update-capi")
def update_capi() -> None:
    """Refresh lib/pythoncapi_compat.h from upstream."""
    rich.print("[yellow]...[/] updating pythoncapi-compat")
    LIB_PATH.mkdir(parents=True, exist_ok=True)
    (LIB_PATH / "pythoncapi_compat.h").write_bytes(
        urllib3.request(
            "GET", COMPAT_SCRIPT, headers={"User-Agent": DEFAULT_USER_AGENT}
        ).data
    )
    rich.print("[green][+][/] done — commit and test")


@app.command()
def download(version: str) -> None:
    """Download refs and create future_3XX.h scaffold from the capsule."""
    version_minor = parse_version(version)
    slots = load_capsule_slots()
    create_header_if_needed(version_minor, slots)

    if version_minor < 11:
        rich.print(
            f"[white on red][WARNING][/] 3.{version_minor} may need deadsnakes for _asynciomodule.c"
        )
        rich.print(
            f"[blue]VISIT ->[/] https://github.com/deadsnakes/py3.{version_minor}"
        )
        return

    download_version(version_minor)


@app.command()
def scaffold(
    version: str,
    force: bool = Option(
        False,
        "--force",
        help="Replace the generated stubs block even if it already exists",
    ),
) -> None:
    """Insert/update capsule function stubs inside future_3XX.h."""
    version_minor = parse_version(version)
    slots = load_capsule_slots()
    path = future_header_path(version_minor)

    if not path.exists():
        rich.print(
            f"[...] header missing — creating full scaffold for 3.{version_minor}"
        )
        create_header_if_needed(version_minor, slots)
        return

    text = path.read_text(encoding="utf-8")
    stubs = render_stubs_block(slots, version_minor)

    if STUBS_BEGIN in text and not force:
        # Preserve hand-written bodies: only refresh if user asks --force
        rich.print(
            f"[yellow]![/] {path.name} already has a generated stubs block. "
            "Refusing to overwrite (bodies may be hand-edited)."
        )
        rich.print("[dim]Use --force to replace the entire stubs region.[/]")
        rich.print(f"[dim]Or run: python tools/fetch.py status 3.{version_minor}[/]")
        return

    new_text = replace_or_append_stubs(text, stubs)
    path.write_text(new_text, encoding="utf-8")
    rich.print(f"[green][+][/] updated stubs in {path.relative_to(AIOCAPI_PATH)}")
    rich.print(f"[dim]{len(slots)} slots from aiocapi.h[/]")


@app.command("gen-capsule")
def gen_capsule_code(
    version: str,
    write: bool = Option(
        False,
        "--write",
        help="Also write tools/capi_implemented_code_3XX.inc",
    ),
) -> None:
    """Preview of AioCAPI function-pointer table for this version."""
    version_minor = parse_version(version)
    slots = load_capsule_slots()
    table = render_capsule_header_code(version_minor, slots)
    rich.print(table)
    if write:
        out = Path(__file__).parent / f"capi_implemented_code_3{version_minor}.inc"
        out.write_text(table, encoding="utf-8")
        rich.print(f"[green][+][/] wrote {out.relative_to(AIOCAPI_PATH)}")


@app.command("gen-table")
def gen_table(
    version: str,
    write: bool = Option(
        False,
        "--write",
        help="Also write tools/capi_table_3XX.inc",
    ),
) -> None:
    """Preview of AioCAPI function-pointer table for this version."""
    version_minor = parse_version(version)
    slots = load_capsule_slots()
    table = render_capi_table(slots, version_minor)
    rich.print(table)
    if write:
        out = Path(__file__).parent / f"capi_table_3{version_minor}.inc"
        out.write_text(table, encoding="utf-8")
        rich.print(f"[green][+][/] wrote {out.relative_to(AIOCAPI_PATH)}")


@app.command()
def status(
    version: str = Argument(None, help="e.g. 3.12 — omit for all headers"),
) -> None:
    """Show which capsule slots look implemented vs still TODO."""
    slots = load_capsule_slots()

    if version:
        versions = [parse_version(version)]
    else:
        versions = sorted(
            int(p.stem.split("_3")[1])
            for p in LIB_PATH.glob("future_3*.h")
            if p.stem.startswith("future_3")
        )
        if not versions:
            rich.print("[yellow]![/] no future_3XX.h files under src/aiocapi/lib/")
            raise Exit(0)

    rich.print(f"[bold]Capsule slots:[/] {len(slots)} (from aiocapi.h)\n")

    for ver in versions:
        path = future_header_path(ver)
        rich.print(f"[bold cyan]3.{ver}[/] ({path.relative_to(AIOCAPI_PATH)})")
        if not path.exists():
            rich.print("  [red]missing header[/] — run: download / scaffold")
            continue

        text = path.read_text(encoding="utf-8")
        done = 0
        for slot in slots:
            ok = slot_implemented_in_text(text, slot, ver)
            if ok:
                done += 1
                rich.print(f"  [green]OK[/]  {slot.name}")
            else:
                rich.print(f"  [red]TODO[/] {slot.name}  -> {slot.impl_name(ver)}")

        # Struct placeholder heuristic
        if "/* TODO: paste FutureObj" in text or "/* ... */" in text:
            rich.print("  [yellow]![/] FutureObj/TaskObj layouts still look empty")

        refs = REFS_PATH / f"asyncio_3{ver}.c"
        if refs.exists():
            rich.print(f"  [dim]refs:[/] {refs.relative_to(AIOCAPI_PATH)}")
        else:
            rich.print(f"  [yellow]![/] no refs/asyncio_3{ver}.c — run download")

        percentage = (done / len(slots)) * 100
        rich.print(
            f"  [bold]{done}/{len(slots)}[/] function slots look implemented [bold green]{percentage:0.2f}%[/]\n"
        )


@app.command("list-slots")
def list_slots() -> None:
    """List function slots parsed from aiocapi.h."""
    slots = load_capsule_slots()
    for s in slots:
        rich.print(f"[cyan]{s.name}[/] :: {s.return_type} ({s.params})")
    rich.print(f"\n[bold]{len(slots)}[/] slots")


@app.command("install-tests")
def install_tests(
    version: str | None = Argument(
        None, help="e.g. 3.12 (defaults to current interpreter)"
    ),
    force: bool = Option(False, "--force", help="Overwrite existing test package"),
) -> None:
    """Download CPython's Lib/test into the active interpreter's stdlib.

    Needed because uv-managed (python-build-standalone) builds omit the
    test package.  Safe for development / CI only.
    """
    import sys
    import sysconfig
    import tarfile
    import tempfile

    # 1. Resolve interpreter + full version
    if version is None:
        major, minor, micro, *_ = sys.version_info
        full = f"{major}.{minor}.{micro}"
    else:
        # map 3.12 -> current patch of that series or require full version
        full = version

    stdlib = Path(sysconfig.get_path("stdlib"))
    dest = stdlib / "test"

    if dest.is_dir() and not force:
        try:
            import test  # noqa: F401

            rich.print("[green]test package already present[/]")
            return
        except ImportError:
            pass

    url = f"https://www.python.org/ftp/python/{full}/Python-{full}.tgz"
    rich.print(f"[cyan]Downloading[/] {url}")

    with tempfile.TemporaryDirectory() as tmp:
        tgz = os.path.join(tmp, "Python.tgz")
        data = urllib3.request(
            "GET",
            url,
            headers={"User-Agent": DEFAULT_USER_AGENT},
        ).data

        with open(tgz, "wb") as w:
            w.write(data)

        with tarfile.open(tgz) as tf:
            # extract only members under Python-*/Lib/test/
            members = [
                m
                for m in tf.getmembers()
                if "/Lib/test/" in m.name or m.name.endswith("/Lib/test")
            ]
            tf.extractall(tmp, members=members, filter="fully_trusted")

        src = next(Path(tmp).rglob("Lib/test"))
        if dest.exists():
            shutil.rmtree(dest)
        shutil.copytree(src, dest)

    rich.print(f"[green]+[/] installed test package -> {dest}")




# TODO (Vizonex): Command that removes common mistakes that sometimes 
# take hours before they are uncovered. Examples: MOD_STATE_CAST(self) 
# where self instead of the module state is recast.





if __name__ == "__main__":
    app()
