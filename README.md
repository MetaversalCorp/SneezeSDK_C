# SneezeSDK_C — C SDK for Sneeze WASM Modules

SneezeSDK_C is the guest-side C binding for writing WebAssembly modules that run
inside the Open Metaverse Browser, developed by the Open Metaverse Browser
Initiative (OMBI), a project under the Metaverse Standards Forum. It layers an
ergonomic, flat set of typed C functions over the canonical ABI
(`sneeze_abi.h`), mirroring the Rust and C++ SDKs function for function.

A guest module talks to the engine through exactly **one host import**
(`Sneeze.Call`) and **seven exports** (`Alloc`, `Free`, `Notify`, `Init`, `Open`,
`Close`, `Shutdown`). You never write those exports: linking the SDK sources
provides them and routes each lifecycle event to your `Instance_*` hook.

The object model is rooted at a **`HOST*`**. The engine hands your `Instance_Open`
a `HOST*` that stays valid for that fabric's lifetime (allocated at `Open`, freed
at `Close`). From it you reach the singleton subsystems (`Console_*`,
`Storage_*`, `Data_*`, `Services_*`), the node-tree API (`Fabric_*`), the clock
(`Chrono_*`, `Performance_*`, `Timer_*`), and the immutable Open snapshot
(`Location_*`, `Resource_*`, `Container_*`, `Signature_*`, `Agent_*`,
`Modules_*`). Nodes are many per fabric, so an `HNODE` carries its own composed
index and is mutated by it. Builders are `HMAPOBJECT` handles filled with
`MapObject_*` and then handed to `Fabric_Node_Root` / `Fabric_Node_Open`.

Building a module conceptually has one phase: **compile the SDK sources plus your
module source into a single standalone `.wasm`** with Emscripten. There is no
CMake, no dependency tree, and no static library. The only external input is the
ABI header from the sibling **SneezeSDK** repository.

The build output is **platform independent**. One `.wasm` file runs on Windows,
macOS, and Linux hosts, so you do not produce per-platform artifacts.

---

## Documentation

This README covers building and the full C API surface. Two other bodies of
documentation exist:

- **The SDK reference docs** - the cross-language API manual lives in the sibling
  **SneezeSDK** repository under `docs/`. Start at `docs/README.md`, then
  `docs/c-sdk.md` (what is specific to C), `docs/incorporating-the-abi.md` (how
  a guest SDK consumes the ABI header), and `docs/api/*.md` - one page per class
  (`CONSOLE`, `STORAGE`, `DATA`, `SERVICE`, `MAPOBJECT`, `FABRIC`, `NODE`,
  `MOMENT`, `CHRONO`, `PERFORMANCE`, `TIMER`, `INSTANCE`, `SNAPSHOT`,
  `LOCATION`, `RESOURCE`, `CONTAINER`, `SIGNATURE`, `AGENT`, `MODULE`, `SCENE`).
  That manual carries the semantics; this README lists the C spelling of every
  call.
- **The canonical ABI** - `sneeze_abi.h` in the **SneezeSDK** repository is the
  contract between guest and host. Every type, enum, and wire struct this SDK
  exposes comes from there. The ABI wins if this README ever drifts.

---

## Prerequisites

You need the following installed before building. Open a terminal and check each one:

| Tool | Purpose | Check command | Minimum version |
|------|---------|---------------|-----------------|
| **Git** | Clones this repo and the sibling ABI repo | `git --version` | any |
| **Emscripten SDK** | Provides `emcc`, the only compiler used here | `emcc --version` | any current emsdk release |
| **Python 3** | Required by `emsdk` itself to install and activate the toolchain ^1 | `python3 --version` (Linux/macOS) or `python --version` (Windows) | 3.10 |
| **SneezeSDK** (sibling clone) | Supplies the canonical ABI header `sneeze_abi.h` ^2 | `test -f ../SneezeSDK/include/sneeze_abi.h` (Linux/macOS) or `dir ..\SneezeSDK\include\sneeze_abi.h` (Windows) | same `main` revision as this repo |
| **Make** (optional) | Only for the convenience `Makefile`; the documented builds call `emcc` directly | `make --version` | any |

^1 Python is a **build-time** requirement of `emsdk`, not a runtime one - no
Python runs inside the module. `emsdk` refuses to install on Python older than
3.10. On macOS the Xcode-provided `/usr/bin/python3` is often 3.9 and too old;
see [Python 3](#python-3).

^2 This repository does **not** vendor `sneeze_abi.h`. Its own `include/`
directory contains only `sneeze.h`. Seeing just that one file is correct and
expected - see [SneezeSDK (ABI header)](#sneezesdk-abi-header).

If all checks print a version, skip ahead to [Quick Start](#quick-start).
Otherwise, install what is missing:

---

### Git

- **Windows:** Download from [git-scm.com](https://git-scm.com/). Accept defaults. When asked about PATH, choose "Git from the command line and also from 3rd-party software."
- **Linux:** `sudo apt install git` (Debian/Ubuntu) or `sudo dnf install git` (Fedora)
- **macOS:** `xcode-select --install`

---

### Emscripten SDK

Emscripten is the only compiler toolchain used here. The build invokes `emcc`
directly - there is no CMake step.

Install, activate, then load the environment. **`install` must run before
`activate`**; activating alone fails with "tool is not installed and therefore
cannot be activated".

```bash
git clone https://github.com/emscripten-core/emsdk.git
cd emsdk
./emsdk install latest
./emsdk activate latest
```

Then load it into your shell:

- **Linux / macOS:** `source ./emsdk_env.sh` in every new terminal. To persist, append it to your shell profile: `echo 'source "<path-to-emsdk>/emsdk_env.sh"' >> ~/.zprofile` (zsh) or `~/.bashrc` (bash).
- **Windows:** run `emsdk_env.bat` (cmd) or `emsdk_env.ps1` (PowerShell) in the shell where you build, or add the activated SDK to PATH permanently as the emsdk docs describe.

Verify with **`emcc -v`** - the plain command, not `./emcc`. There is no `emcc`
script in the emsdk root; `emsdk_env` puts the real one (under
`emsdk/upstream/emscripten/`) on your PATH.

---

### Python 3

`emsdk` runs on Python and requires **3.10 or newer**. Nothing in the built
module uses Python.

- **Windows:** Download from [python.org](https://www.python.org/downloads/). During installation, check **"Add python.exe to PATH"**. You may also need to disable the Windows Store alias: **Settings > Apps > Advanced app settings > App execution aliases** - turn off `python.exe` and `python3.exe`.
- **Linux:** `sudo apt install python3` (Debian/Ubuntu) or `sudo dnf install python3` (Fedora). Usually pre-installed.
- **macOS:** `brew install python3` (requires [Homebrew](https://brew.sh/)) or download from [python.org](https://www.python.org/downloads/).

On macOS, `which python3` often resolves to Xcode's `/usr/bin/python3`, which
can be 3.9 and too old for `emsdk` even when a newer Homebrew Python is
installed. Put Homebrew ahead of it on PATH, or point `emsdk` at it directly:

```bash
export PATH="/opt/homebrew/bin:$PATH"          # Apple Silicon Homebrew prefix
export EMSDK_PYTHON="$(brew --prefix python@3.14)/bin/python3"
```

On Apple Silicon, install Homebrew packages natively - `brew` run under Rosetta
against the ARM prefix (`/opt/homebrew`) fails with "Cannot install under
Rosetta 2 in ARM default prefix". Prefix the command if needed:
`arch -arm64 brew install python@3.14`.

---

### SneezeSDK (ABI header)

`sneeze.h` opens with `#include "sneeze_abi.h"`, and that header ships in a
**separate repository**. Clone **SneezeSDK** *beside* this tree (same parent
directory), never inside it:

```
<parent>/                     wherever you keep your clones (any path, any name)
+-- SneezeSDK/                canonical ABI
|   +-- include/
|       +-- sneeze_abi.h      <-- the required header
+-- SneezeSDK_C/              this repo
    +-- include/
    |   +-- sneeze.h          <-- the only header here, by design
    +-- examples/cstool/      <-- run emcc from here
```

Clone it once (from any directory that will become `<parent>`):

```bash
cd <parent>
git clone https://github.com/MetaversalCorp/SneezeSDK.git SneezeSDK
```

**SneezeSDK_CS**, **SneezeSDK_Rust**, and the **Sneeze** engine repo are different
trees. None of them supplies `sneeze_abi.h` for this build.

Keep **SneezeSDK** and **SneezeSDK_C** on the **same branch** (normally `main`).
The ABI and this SDK move together, and a stale ABI produces compile errors that
look unrelated to versioning - see
[Keeping the ABI in sync](#keeping-the-abi-in-sync).

---

## Quick Start

There is one command. Run it **from `examples/cstool`** - every path in it is
relative to that directory, so running from the repo root fails with "No such
file or directory" on the first source file.

`emcc` is identical on every platform; only the shell's line-continuation
character differs (`^` in Windows `cmd`, `` ` `` in PowerShell, `\` in bash).
The single-line forms below sidestep that entirely.

### Windows (PowerShell)

```powershell
cd examples\cstool
New-Item -ItemType Directory -Force wasm | Out-Null
emcc -std=c11 -Os -Wno-address-of-packed-member -I..\..\include -I..\..\src -I..\..\..\SneezeSDK\include -sSTANDALONE_WASM -sWASM_BIGINT --no-entry -sERROR_ON_UNDEFINED_SYMBOLS=0 -sMALLOC=emmalloc ..\..\src\sneeze_ffi.c ..\..\src\sneeze_json.c ..\..\src\sneeze_snapshot.c ..\..\src\sneeze_mapobject.c ..\..\src\sneeze_objects.c ..\..\src\sneeze_moment.c ..\..\src\sneeze_instance.c src\module.c -o wasm\module_c.wasm
```

### Windows (`cmd`)

```bat
cd examples\cstool
if not exist wasm mkdir wasm
emcc -std=c11 -Os -Wno-address-of-packed-member ^
     -I..\..\include -I..\..\src -I..\..\..\SneezeSDK\include ^
     -sSTANDALONE_WASM -sWASM_BIGINT --no-entry ^
     -sERROR_ON_UNDEFINED_SYMBOLS=0 -sMALLOC=emmalloc ^
     ..\..\src\sneeze_ffi.c ..\..\src\sneeze_json.c ..\..\src\sneeze_snapshot.c ^
     ..\..\src\sneeze_mapobject.c ..\..\src\sneeze_objects.c ..\..\src\sneeze_moment.c ..\..\src\sneeze_instance.c ^
     src\module.c -o wasm\module_c.wasm
```

### macOS / Linux (`bash`)

```bash
cd examples/cstool
mkdir -p wasm
emcc -std=c11 -Os -Wno-address-of-packed-member \
     -I../../include -I../../src -I../../../SneezeSDK/include \
     -sSTANDALONE_WASM -sWASM_BIGINT --no-entry \
     -sERROR_ON_UNDEFINED_SYMBOLS=0 -sMALLOC=emmalloc \
     ../../src/sneeze_ffi.c ../../src/sneeze_json.c ../../src/sneeze_snapshot.c \
     ../../src/sneeze_mapobject.c ../../src/sneeze_objects.c ../../src/sneeze_moment.c ../../src/sneeze_instance.c \
     src/module.c -o wasm/module_c.wasm
```

All three write the same artifact: **`examples/cstool/wasm/module_c.wasm`**.
macOS and Linux do not need separate builds - WebAssembly is platform neutral.

### Build flags

| Flag | Why it is there |
|------|-----------------|
| `-I../../include` | Finds `sneeze.h` (this repo) |
| `-I../../src` | Finds the SDK's internal headers (`sneeze_ffi.h`, `sneeze_json.h`, `sneeze_snapshot.h`) |
| `-I../../../SneezeSDK/include` | Finds the canonical ABI header `sneeze_abi.h` in the sibling repo |
| `-std=c11` | The SDK sources are C11 |
| `-Os` | Optimize for size - guest modules are fetched over the network |
| `-Wno-address-of-packed-member` | `SNEEZE_ABI_MAPOBJECT` is deliberately byte-packed (its layout *is* the wire format); unaligned field access is fine on wasm |
| `-sSTANDALONE_WASM` | Emit a plain `.wasm` with no JavaScript glue |
| `--no-entry` | Reactor module: no `main`; the engine drives the lifecycle exports |
| `-sWASM_BIGINT` | Keeps the ABI's `i64` values (fabric index, node index, the `Call` return) native across the boundary instead of splitting them into pairs |
| `-sERROR_ON_UNDEFINED_SYMBOLS=0` | Leaves `Sneeze.Call` as an unresolved import the host supplies |
| `-sMALLOC=emmalloc` | Small allocator, appropriate for a guest module |

### The optional Makefile

`Makefile` at the repo root wraps the same `emcc` invocation. It expects the ABI
include path via `SNEEZE_ABI_INCLUDE` and writes `build/module.wasm`:

```bash
make SNEEZE_ABI_INCLUDE=<path-to-SneezeSDK>/include
```

The documented, supported path is the direct `emcc` command above. The
`Makefile` is a convenience that builds `examples/cstool/src/module.c`; to
build another module, pass its source as `EXAMPLE`
(`make EXAMPLE=path/to/module.c`).

---

## Verifying the Build

A correct module imports **exactly one** symbol and exports **seven**. Inspect it
with any WebAssembly disassembler - `wasm-dis` (Binaryen, shipped with emsdk
under `upstream/bin/`) or `wasm-objdump` (WABT):

```bash
wasm-dis wasm/module_c.wasm -o module.wat
wasm-objdump -x wasm/module_c.wasm
```

What you should see:

| Kind | Name | Purpose |
|------|------|---------|
| import | `Sneeze.Call` | The single guest -> host crossover; the host supplies it |
| export | `Alloc` | Host allocates guest memory (to place the Open snapshot and event packets) |
| export | `Free` | Host releases guest memory it allocated |
| export | `Notify` | Host -> guest event entry point; decodes the packet and dispatches to `Instance_Timer` |
| export | `Init` | Module loaded, before any fabric; calls `Instance_Init` |
| export | `Open` | A fabric opened; loads the snapshot, acquires the `HOST*`, calls `Instance_Open` |
| export | `Close` | A fabric closed; calls `Instance_Close`, then releases the `HOST*` |
| export | `Shutdown` | Module unloading; calls `Instance_Shutdown` |

Emscripten also emits `memory`, `_initialize`, and a few `emscripten_stack_*`
helpers. Those are harmless - the engine looks up only the seven names above.
See [Runtime initialization](#runtime-initialization) for why `_initialize` is
never called by the engine.

---

## The cstool example

`examples/cstool` is the C version of the "single stool" fabric: a spatial
fabric that puts one 3D model on screen. It is the smallest complete example -
a guest module, its manifest, and the model it draws.

```
examples/cstool/
+-- cwasm.json          the spatial fabric (the scene, as data)
+-- src/module.c        the guest module source
+-- wasm/module_c.wasm  the compiled module (build output)
+-- assets/Stool.glb    the 3D model
```

### What the module does

`src/module.c` implements one lifecycle hook, `Instance_Open`, which the engine
calls once when a fabric loads the module. It logs a line, builds a physical map
object named "Stool" that references the model, creates it as the fabric's root
node, and doubles its scale:

```c
#include "sneeze.h"

void Instance_Open (HOST* pHost)
{
   HMAPOBJECT pRoot = MapObject_Physical ();
   HNODE      qwNode;

   Console_Log (pHost, "hello from wasm");

   MapObject_Name      (pRoot, "Stool");
   MapObject_Reference (pRoot, "assets/Stool.glb");

   qwNode = Fabric_Node_Root (pHost, pRoot);

   if (Node_IsValid (qwNode))
   {
      Node_Scale_Set (qwNode, 2.0);
   }

   MapObject_Free (pRoot);
}
```

You never write the raw ABI exports (`Alloc`, `Free`, `Open`, ...) - linking the
SDK sources provides them and routes `Open` to your `Instance_Open`.

### The fabric

`cwasm.json` is the scene as data. It names the container, lists the modules to
run, and carries an (empty here) `Data` block:

```json
{
   "Container": "example-cwasm",
   "Services": [],
   "Modules": [
      { "sUrl": "wasm/module_c.wasm" },
      { "sUrl": "wasm/testapi.wasm" }
   ],
   "Data": {
   }
}
```

The engine loads each module in turn. `module_c.wasm` runs the code above to
build the scene; `testapi.wasm` is a separate API-exercise module that draws
nothing. The model address in the module (`assets/Stool.glb`) is relative to the
fabric, so `Stool.glb` sits under `assets/` beside `cwasm.json`.

**`Modules` is an array of objects, one per module** - exactly as shown above.
Do not repeat `sUrl` inside a single object to load two modules: JSON keeps only
the last duplicate key, so this silently loads `testapi.wasm` alone and you get
an empty scene.

```json
"Modules": [
   { "sUrl": "wasm/module_c.wasm" },
   { "sUrl": "wasm/testapi.wasm" }
]
```

Each module is fetched and opened against the same fabric and receives the same
snapshot. Only modules that actually call `Fabric_Node_*` add visible geometry;
a module that just logs or exercises APIs draws nothing on its own.

### Running it

The browser loads a fabric from the network, not from local disk. Upload
`cwasm.json`, `wasm/module_c.wasm`, and `assets/Stool.glb` to a web server
**keeping the same relative layout** (the manifest's `sUrl` values and the
module's `assets/Stool.glb` reference are both fabric-relative), then open the
fabric's URL in the browser.

On load the engine logs the instantiation and the export lookup, so a successful
run looks roughly like:

```
INFO: WASM_INSTANCE Instantiated [https://<host>/wasm/module_c.wasm]
      (exports: Init=1 Shutdown=1 Open=1 Close=1)
```

followed by your `Console_Log` line. Anything logged as `Open trapped` or
`Failed to load WASM` after that points at [Troubleshooting](#troubleshooting).

---

## Function reference

Semantics live in the sibling **SneezeSDK** repository under `docs/api/` (one page
per class). Only the C signatures are given here, grouped in the order they appear
in `include/sneeze.h`.

Three handle types recur throughout:

| Type | Width | Meaning |
|------|-------|---------|
| `HOST*` | pointer | The SDK root handle, one per fabric, stable from `Open` to `Close`. Opaque - do not read its `twFabricIx` field. |
| `HNODE` | 64-bit | A live scene node's composed object index (16-bit class + 48-bit index). |
| `HMAPOBJECT` | 32-bit | A guest-local map-object builder, allocated by a `MapObject_*` factory and released by `MapObject_Free`. |

**Memory:** functions returning `char*` return a `malloc`'d, NUL-terminated string
the caller frees with `free()`, or `NULL` for a missing value. Functions returning
`const char*` return a stable pointer owned by the SDK, valid until the next
`Open`, never `NULL` (a missing field yields an empty string).

### SDK version

This SDK's own release version, from `include/sneeze_version.h`. Distinct from
`SNEEZE_ABI_VERSION` (declared in `sneeze_abi.h`), which versions the wire
framing and moves only on a breaking packet-format change. See
[Versioning](#versioning).

```c
const char* Sdk_Version (void);        // "0.3.0" - a literal, never free it

#define SNEEZE_SDK_VERSION_MAJOR   0
#define SNEEZE_SDK_VERSION_MINOR   3
#define SNEEZE_SDK_VERSION_PATCH   0
#define SNEEZE_SDK_VERSION_STRING  "0.3.0"
```

### Instance

See SneezeSDK `docs/api/INSTANCE.md`. Define any subset; each has a do-nothing
weak default in the SDK. Key per-fabric state by the `HOST*` value.

```c
void Instance_Init     (void);
void Instance_Open     (HOST* pHost);
void Instance_Close    (HOST* pHost);
void Instance_Shutdown (void);
void Instance_Timer    (HOST* pHost, uint64_t twTimerIx, uint64_t qwParam);
void Instance_Request  (HOST* pHost, HREQUEST pRequest, bool bSuccess);

void Instance_Socket_Opened   (HOST* pHost, HSOCKET pSocket);
void Instance_Socket_Received (HOST* pHost, HSOCKET pSocket, bool bBinary, int64_t nSize);
void Instance_Socket_Failed   (HOST* pHost, HSOCKET pSocket);
void Instance_Socket_Closed   (HOST* pHost, HSOCKET pSocket, int32_t nCode, bool bClean);
```

### Console

See SneezeSDK `docs/api/CONSOLE.md`.

```c
void Console_Log             (HOST* pHost, const char* sText);
void Console_Debug           (HOST* pHost, const char* sText);
void Console_Info            (HOST* pHost, const char* sText);
void Console_Warn            (HOST* pHost, const char* sText);
void Console_Error           (HOST* pHost, const char* sText);
void Console_Group           (HOST* pHost, const char* sText);
void Console_Group_Collapsed (HOST* pHost, const char* sText);
void Console_Count           (HOST* pHost, const char* sText);
void Console_Count_Reset     (HOST* pHost, const char* sText);
void Console_Time            (HOST* pHost, const char* sText);
void Console_Time_End        (HOST* pHost, const char* sText);
void Console_Time_Log        (HOST* pHost, const char* sText);
void Console_Assert          (HOST* pHost, bool bCondition, const char* sText);
void Console_Group_End       (HOST* pHost);
```

### Storage

See SneezeSDK `docs/api/STORAGE.md`. `eScope` is an `enum eSNEEZE_ABI_SILO_SCOPE`.
An empty path (`""`) addresses the scope's whole root document.

```c
bool  Storage_Has    (HOST* pHost, enum eSNEEZE_ABI_SILO_SCOPE eScope, const char* sPath);
char* Storage_Get    (HOST* pHost, enum eSNEEZE_ABI_SILO_SCOPE eScope, const char* sPath);
bool  Storage_Set    (HOST* pHost, enum eSNEEZE_ABI_SILO_SCOPE eScope, const char* sPath, const char* sJson);
bool  Storage_Remove (HOST* pHost, enum eSNEEZE_ABI_SILO_SCOPE eScope, const char* sPath);
```

### Data

See SneezeSDK `docs/api/DATA.md`. The immutable analog of storage: `Has` and `Get`
only, no scope.

```c
bool  Data_Has (HOST* pHost, const char* sPath);
char* Data_Get (HOST* pHost, const char* sPath);
```

### Services

See SneezeSDK `docs/api/SERVICE.md`. Read-only and on-demand, keyed by service
name. `Get` returns the named service's whole JSON object as text for the module
to parse itself.

```c
bool  Services_Has (HOST* pHost, const char* sName);
char* Services_Get (HOST* pHost, const char* sName);
```

### Map-object builder

See SneezeSDK `docs/api/MAPOBJECT.md`. A class factory (or `MapObject_New`)
allocates a builder; fill it with the setters, hand it to `Fabric_Node_Root` /
`Fabric_Node_Open`, then release it with `MapObject_Free`. `dwColor` is
`0xRRGGBB`, packed into `fColor`'s bits.

```c
HMAPOBJECT MapObject_New         (uint16_t wClass);
HMAPOBJECT MapObject_Root        (void);
HMAPOBJECT MapObject_Celestial   (void);
HMAPOBJECT MapObject_Terrestrial (void);
HMAPOBJECT MapObject_Physical    (void);
HMAPOBJECT MapObject_Panel       (void);
HMAPOBJECT MapObject_Light       (void);
void       MapObject_Free        (HMAPOBJECT pObject);

void MapObject_Parent     (HMAPOBJECT pObject, uint16_t wClass, uint64_t twObjectIx);
void MapObject_ObjectIx   (HMAPOBJECT pObject, uint64_t twObjectIx);
void MapObject_Name       (HMAPOBJECT pObject, const char* sName);
void MapObject_Reference  (HMAPOBJECT pObject, const char* sReference);
void MapObject_Type       (HMAPOBJECT pObject, uint8_t bType);
void MapObject_Subtype    (HMAPOBJECT pObject, uint8_t bSubtype);
void MapObject_Position   (HMAPOBJECT pObject, double dX, double dY, double dZ);
void MapObject_Rotation   (HMAPOBJECT pObject, double dX, double dY, double dZ, double dW);
void MapObject_Scale      (HMAPOBJECT pObject, double dScale);
void MapObject_Scale_Axes (HMAPOBJECT pObject, double dX, double dY, double dZ);
void MapObject_Bound      (HMAPOBJECT pObject, double dX, double dY, double dZ);
void MapObject_Orbit      (HMAPOBJECT pObject, double dA, double dB, int64_t dttxPeriod, int64_t dttxOrigin);
void MapObject_Properties_Celestial (HMAPOBJECT pObject, float fMass, float fGravity, uint32_t dwColor, float fBrightness, float fReflectivity);
void MapObject_Properties_Light     (HMAPOBJECT pObject, float fOpeningAngle, float fFalloffAngle, uint32_t dwColor, float fBrightness);
```

### Fabric

See SneezeSDK `docs/api/FABRIC.md`. The first two calls hand the fabric to a
browser-assigned map service (after which the module no longer mutates its nodes
directly). `SNEEZE_MAP_SERVICE` is a typedef of `SNEEZE_ABI_MAP_SERVICE`.

```c
bool  Fabric_Node_Map_Service    (HOST* pHost, const SNEEZE_MAP_SERVICE* pService);
bool  Fabric_Node_Map_Service_Ex (HOST* pHost, const char* sName);
HNODE Fabric_Node_Map_Data       (HOST* pHost, const char* sPath);
HNODE Fabric_Node_Root           (HOST* pHost, HMAPOBJECT pObject);
HNODE Fabric_Node_Open           (HOST* pHost, HMAPOBJECT pObject);
bool  Fabric_Node_Close          (HOST* pHost, HNODE qwComposed);
```

### Node

See SneezeSDK `docs/api/NODE.md`. Writes carry the `_Set` suffix; reads take the
bare name. Numeric reads return `false` when the node is gone; string reads are
malloc'd (caller frees) or `NULL` when unset. `Node_Class` / `Node_ObjectIx` /
`Node_IsValid` are pure guest-side reads of the handle (`IsValid` is `false` only
when the creating call failed).

```c
void Node_Position_Set   (HNODE qwComposed, double dX, double dY, double dZ);
void Node_Rotation_Set   (HNODE qwComposed, double dX, double dY, double dZ, double dW);
void Node_Scale_Set      (HNODE qwComposed, double dScale);
void Node_Scale_Axes_Set (HNODE qwComposed, double dX, double dY, double dZ);
void Node_Bound_Set      (HNODE qwComposed, double dX, double dY, double dZ);
void Node_Name_Set       (HNODE qwComposed, const char* sName);
void Node_Resource_Set   (HNODE qwComposed, const char* sUrl);
void Node_Panel_Set      (HNODE qwComposed, const char* sRml);

bool  Node_Position   (HNODE qwComposed, double* pX, double* pY, double* pZ);
bool  Node_Rotation   (HNODE qwComposed, double* pX, double* pY, double* pZ, double* pW);
bool  Node_Scale      (HNODE qwComposed, double* pScale);
bool  Node_Scale_Axes (HNODE qwComposed, double* pX, double* pY, double* pZ);
bool  Node_Bound      (HNODE qwComposed, double* pX, double* pY, double* pZ);
char* Node_Name       (HNODE qwComposed);
char* Node_Resource   (HNODE qwComposed);
char* Node_Panel      (HNODE qwComposed);

uint16_t Node_Class    (HNODE qwComposed);
uint64_t Node_ObjectIx (HNODE qwComposed);
bool     Node_IsValid  (HNODE qwComposed);
```

### Moment

See SneezeSDK `docs/api/MOMENT.md`. `SNEEZE_MOMENT` is a typedef of
`SNEEZE_ABI_MOMENT` - an 80-byte guest-resident struct held by value. One host
call fills the instant on all four scales (`ut` ms since 1970, `wt` 1/64 s since
1601, `tt` 1/64 s of TT since J2000.0, `mt` 1/100 metaversal second since
J2000.0) and its UTC, local and MTC breakdowns, so every getter reads a cached
field. UTC, LOCAL and MTC are zones (ways to display an instant); mt is how one
is stored. A zeroed MOMENT (`Moment_IsValid == false`) is the invalid sentinel.
Setters re-cross to the host, which rolls fields over (JS `Date` style; an MTC
minute of 120 is the next hour and 20 minutes). Formatters returning `char*`
yield an empty string on failure, never `NULL`.

```c
SNEEZE_MOMENT Moment_Null       (void);
SNEEZE_MOMENT Moment_From_Ut    (int64_t ut);
SNEEZE_MOMENT Moment_From_Wt    (int64_t wt);
SNEEZE_MOMENT Moment_From_Tt    (int64_t tt);
SNEEZE_MOMENT Moment_From_Mt    (int64_t mt);
SNEEZE_MOMENT Moment_From_Parts (int32_t nYear, int32_t nMonth, int32_t nDay, int32_t nHour, int32_t nMinute, int32_t nSecond, enum eSNEEZE_ABI_CHRONO_ZONE eZone);
SNEEZE_MOMENT Moment_Parse      (const char* sText, enum eSNEEZE_ABI_CHRONO_ZONE eZone);

bool    Moment_IsValid (const SNEEZE_MOMENT* pMoment);
int64_t Moment_Ut      (const SNEEZE_MOMENT* pMoment);
int64_t Moment_Wt      (const SNEEZE_MOMENT* pMoment);
int64_t Moment_Tt      (const SNEEZE_MOMENT* pMoment);
int64_t Moment_Mt      (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Zone    (const SNEEZE_MOMENT* pMoment);           // local offset from UTC, minutes east

int32_t Moment_Year    (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Month   (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Day     (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Weekday (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Hour    (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Minute  (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Second  (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Milli   (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Tick    (const SNEEZE_MOMENT* pMoment);

int32_t Moment_Year_Utc    (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Month_Utc   (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Day_Utc     (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Weekday_Utc (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Hour_Utc    (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Minute_Utc  (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Second_Utc  (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Milli_Utc   (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Tick_Utc    (const SNEEZE_MOMENT* pMoment);

int32_t Moment_Year_Mtc      (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Month_Mtc     (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Day_Mtc       (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Hour_Mtc      (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Minute_Mtc    (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Second_Mtc    (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Hundredth_Mtc (const SNEEZE_MOMENT* pMoment);

void Moment_Year_Set   (SNEEZE_MOMENT* pMoment, int32_t nYear);
void Moment_Month_Set  (SNEEZE_MOMENT* pMoment, int32_t nMonth);
void Moment_Day_Set    (SNEEZE_MOMENT* pMoment, int32_t nDay);
void Moment_Hour_Set   (SNEEZE_MOMENT* pMoment, int32_t nHour);
void Moment_Minute_Set (SNEEZE_MOMENT* pMoment, int32_t nMinute);
void Moment_Second_Set (SNEEZE_MOMENT* pMoment, int32_t nSecond);
void Moment_Milli_Set  (SNEEZE_MOMENT* pMoment, int32_t nMilli);
void Moment_Tick_Set   (SNEEZE_MOMENT* pMoment, int32_t nTick);

void Moment_Year_Utc_Set   (SNEEZE_MOMENT* pMoment, int32_t nYear);
void Moment_Month_Utc_Set  (SNEEZE_MOMENT* pMoment, int32_t nMonth);
void Moment_Day_Utc_Set    (SNEEZE_MOMENT* pMoment, int32_t nDay);
void Moment_Hour_Utc_Set   (SNEEZE_MOMENT* pMoment, int32_t nHour);
void Moment_Minute_Utc_Set (SNEEZE_MOMENT* pMoment, int32_t nMinute);
void Moment_Second_Utc_Set (SNEEZE_MOMENT* pMoment, int32_t nSecond);
void Moment_Milli_Utc_Set  (SNEEZE_MOMENT* pMoment, int32_t nMilli);
void Moment_Tick_Utc_Set   (SNEEZE_MOMENT* pMoment, int32_t nTick);

void Moment_Year_Mtc_Set      (SNEEZE_MOMENT* pMoment, int32_t nYear);
void Moment_Month_Mtc_Set     (SNEEZE_MOMENT* pMoment, int32_t nMonth);
void Moment_Day_Mtc_Set       (SNEEZE_MOMENT* pMoment, int32_t nDay);
void Moment_Hour_Mtc_Set      (SNEEZE_MOMENT* pMoment, int32_t nHour);
void Moment_Minute_Mtc_Set    (SNEEZE_MOMENT* pMoment, int32_t nMinute);
void Moment_Second_Mtc_Set    (SNEEZE_MOMENT* pMoment, int32_t nSecond);
void Moment_Hundredth_Mtc_Set (SNEEZE_MOMENT* pMoment, int32_t nHundredth);

void Moment_Ut_Set (SNEEZE_MOMENT* pMoment, int64_t ut);
void Moment_Wt_Set (SNEEZE_MOMENT* pMoment, int64_t wt);
void Moment_Tt_Set (SNEEZE_MOMENT* pMoment, int64_t tt);
void Moment_Mt_Set (SNEEZE_MOMENT* pMoment, int64_t mt);

char* Moment_String_Iso (const SNEEZE_MOMENT* pMoment);
char* Moment_Json       (const SNEEZE_MOMENT* pMoment);
char* Moment_Format     (const SNEEZE_MOMENT* pMoment, enum eSNEEZE_ABI_CHRONO_ZONE eZone, const char* sSpec);
char* Moment_String     (const SNEEZE_MOMENT* pMoment);
char* Moment_String_Utc (const SNEEZE_MOMENT* pMoment);
char* Moment_String_Mtc (const SNEEZE_MOMENT* pMoment);
```

### Chrono

See SneezeSDK `docs/api/CHRONO.md`. The four scale reads skip the struct; `Now`
fills a fresh MOMENT.

```c
int64_t       Chrono_Ut  (HOST* pHost);
int64_t       Chrono_Wt  (HOST* pHost);
int64_t       Chrono_Tt  (HOST* pHost);
int64_t       Chrono_Mt  (HOST* pHost);
SNEEZE_MOMENT Chrono_Now (HOST* pHost);
```

### Performance

See SneezeSDK `docs/api/PERFORMANCE.md`. `Now` is a 100 ns count since the
fabric's origin; `Origin` is the MOMENT at that origin.

```c
int64_t       Performance_Now    (HOST* pHost);
SNEEZE_MOMENT Performance_Origin (HOST* pHost);
```

### Timer

See SneezeSDK `docs/api/TIMER.md`. Both arming calls return a `twTimerIx` (0 =
failure) and echo `qwParam` on the fire delivered to `Instance_Timer`.

```c
uint64_t Timer_Set      (HOST* pHost, int32_t nValue, enum eSNEEZE_ABI_TIMER_UNIT eUnit, uint64_t qwParam);
uint64_t Timer_Interval (HOST* pHost, int32_t nValue, enum eSNEEZE_ABI_TIMER_UNIT eUnit, uint64_t qwParam);
bool     Timer_Clear    (HOST* pHost, uint64_t twTimerIx);
```

### Network

See SneezeSDK `docs/api/NETWORK.md`. Opens one HTTP exchange as an `HREQUEST`
(0 = the host refused). The URL is resolved host-side against the fabric's own
URL, so `"api/state"` means the fabric's folder. The `_Ex` form pins the response
to a subresource-integrity hash (`"sha256-<hex>"`).

It also opens one WebSocket connection as an `HSOCKET` (0 = the host refused). A
socket URL is **not** resolved - it must be an absolute `ws://` or `wss://` URL,
the rule the browser's `WebSocket` constructor applies. The `_Ex` form offers
subprotocols, comma-separated in order of preference.

```c
HREQUEST Network_Request_Open    (HOST* pHost, enum eSNEEZE_ABI_REQUEST_VERB eVerb, const char* sUrl);
HREQUEST Network_Request_Open_Ex (HOST* pHost, enum eSNEEZE_ABI_REQUEST_VERB eVerb, const char* sUrl, const char* sIntegrity);

HSOCKET  Network_Socket_Open     (HOST* pHost, const char* sUrl);
HSOCKET  Network_Socket_Open_Ex  (HOST* pHost, const char* sUrl, const char* sProtocol);
```

### Request

See SneezeSDK `docs/api/REQUEST.md`. An `XMLHttpRequest` analog: configure, send,
then read the answer from `Instance_Request`. Configuration must precede the
send, the send happens once per handle, and `Request_Close` is the mirror of
`Network_Request_Open` - the guest owns the handle, so an unclosed request keeps
its response buffered host-side for the fabric's life.

`bSuccess` on the callback is **not** the HTTP status: a 404 arrives with
`bSuccess` true and `Request_Status` 404. Only a transport failure (DNS,
connection, timeout, failed integrity check, oversized body) sets it false, and
then `Request_Error` says why. A `GET` is cached; every other verb is not.

The `char*` getters return a malloc'd, NUL-terminated string the caller frees
with `free()`, or `NULL` when there is nothing to report. `Request_Body` returns
a malloc'd buffer and writes its length to `pnSize`.

```c
bool Request_Header_Set  (HREQUEST pRequest, const char* sName, const char* sValue);
bool Request_Timeout_Set (HREQUEST pRequest, int32_t nMilli);

bool Request_Send        (HREQUEST pRequest);
bool Request_Send_Text   (HREQUEST pRequest, const char* sText);
bool Request_Send_Bytes  (HREQUEST pRequest, const uint8_t* aByte, int32_t nSize);

bool Request_Abort       (HREQUEST pRequest);
bool Request_Close       (HREQUEST pRequest);

enum eSNEEZE_ABI_REQUEST_STATE Request_State (HREQUEST pRequest);

int32_t  Request_Status       (HREQUEST pRequest);
char*    Request_Status_Text  (HREQUEST pRequest);
char*    Request_Url          (HREQUEST pRequest);
char*    Request_Header       (HREQUEST pRequest, const char* sName);
char*    Request_Header_All   (HREQUEST pRequest);
uint8_t* Request_Body         (HREQUEST pRequest, int32_t* pnSize);
char*    Request_Text         (HREQUEST pRequest);
int64_t  Request_Size         (HREQUEST pRequest);
char*    Request_Content_Type (HREQUEST pRequest);
char*    Request_Error        (HREQUEST pRequest);
bool     Request_IsCached     (HREQUEST pRequest);
bool     Request_IsValid      (HREQUEST pRequest);
```

```c
void Instance_Open (HOST* pHost)
{
   HREQUEST pRequest = Network_Request_Open (pHost, kSNEEZE_ABI_REQUEST_VERB_GET, "api/state");

   Request_Send (pRequest);
}

void Instance_Request (HOST* pHost, HREQUEST pRequest, bool bSuccess)
{
   if (bSuccess  &&  Request_Status (pRequest) == 200)
   {
      char* sText = Request_Text (pRequest);

      if (sText != NULL)
      {
         Console_Log (pHost, sText);
         free (sText);
      }
   }

   Request_Close (pRequest);
}
```

### Socket

See SneezeSDK `docs/api/SOCKET.md`. A `WebSocket` analog, driven by four
callbacks rather than one. Three things differ from a request. You cannot send
until `Instance_Socket_Opened` fires. Every `Instance_Socket_Received` owes a
`Socket_Recv` - the callback says a message is waiting and how big it is, not what
it holds, and a message you never take stays queued until the bounded queue
overflows (after which messages are dropped and `Socket_Error` says so). And two
calls end a socket: `Socket_Close` ends the connection and leaves the handle
readable, while `Socket_Free` is the mirror of `Network_Socket_Open` and retires
the handle.

`Instance_Socket_Failed` is always followed by `Instance_Socket_Closed` with code
1006, because a failure means no closing handshake happened.

The `char*` getters and `Socket_Recv` follow the same ownership rule as the
request getters: malloc'd, freed by the caller with `free()`, `NULL` when there is
nothing to report.

```c
bool Socket_Send_Text  (HSOCKET pSocket, const char* sText);
bool Socket_Send_Bytes (HSOCKET pSocket, const uint8_t* aByte, int32_t nSize);

bool Socket_Close      (HSOCKET pSocket, int32_t nCode, const char* sReason);
bool Socket_Free       (HSOCKET pSocket);

enum eSNEEZE_ABI_SOCKET_STATE Socket_State (HSOCKET pSocket);

uint8_t* Socket_Recv      (HSOCKET pSocket, int32_t* pnSize);
char*    Socket_Recv_Text (HSOCKET pSocket);
int64_t  Socket_Buffered  (HSOCKET pSocket);
char*    Socket_Url       (HSOCKET pSocket);
char*    Socket_Protocol  (HSOCKET pSocket);
char*    Socket_Error     (HSOCKET pSocket);
bool     Socket_IsValid   (HSOCKET pSocket);
```

```c
void Instance_Open (HOST* pHost)
{
   Network_Socket_Open (pHost, "wss://example.com/chat");
}

void Instance_Socket_Opened (HOST* pHost, HSOCKET pSocket)
{
   Socket_Send_Text (pSocket, "{\"join\":\"lobby\"}");
}

void Instance_Socket_Received (HOST* pHost, HSOCKET pSocket, bool bBinary, int64_t nSize)
{
   char* sText = Socket_Recv_Text (pSocket);

   if (sText != NULL)
   {
      Console_Log (pHost, sText);
      free (sText);
   }
}

void Instance_Socket_Closed (HOST* pHost, HSOCKET pSocket, int32_t nCode, bool bClean)
{
   Socket_Free (pSocket);
}
```

### Snapshot views

See SneezeSDK `docs/api/SNAPSHOT.md`. Parsed once, privately, before
`Instance_Open` runs. Every getter returns a stable pointer valid until the next
`Open`; a missing field yields an empty string, never `NULL`.

```c
// LOCATION - see docs/api/LOCATION.md
const char* Location_Href     (HOST* pHost);
const char* Location_Protocol (HOST* pHost);
const char* Location_Host     (HOST* pHost);
const char* Location_Pathname (HOST* pHost);
const char* Location_Origin   (HOST* pHost);

// RESOURCE - see docs/api/RESOURCE.md
uint64_t    Resource_Id   (HOST* pHost);
const char* Resource_Name (HOST* pHost);

// CONTAINER - see docs/api/CONTAINER.md (Trust is an eSNEEZE_ABI_TRUST value)
const char* Container_Name                (HOST* pHost);
const char* Container_Organization        (HOST* pHost);
const char* Container_OrganizationHash    (HOST* pHost);
const char* Container_Persona             (HOST* pHost);
const char* Container_PersonaHash         (HOST* pHost);
const char* Container_Fingerprint         (HOST* pHost);
int32_t     Container_Trust               (HOST* pHost);
const char* Container_DisplayName         (HOST* pHost);
const char* Container_DisplayOrganization (HOST* pHost);

// SIGNATURE - see docs/api/SIGNATURE.md
const char* Signature_Algorithm      (HOST* pHost);
bool        Signature_IsValid        (HOST* pHost);
bool        Signature_IsChainTrusted (HOST* pHost);
bool        Signature_IsChainExpired (HOST* pHost);

// AGENT - see docs/api/AGENT.md
const char* Agent_Browser_Name    (HOST* pHost);
const char* Agent_Browser_Version (HOST* pHost);
const char* Agent_Engine_Name     (HOST* pHost);
const char* Agent_Engine_Version  (HOST* pHost);
const char* Agent_Platform        (HOST* pHost);
const char* Agent_Language        (HOST* pHost);

// MODULE - see docs/api/MODULE.md
int32_t     Module_Count (HOST* pHost);
const char* Module_Url   (HOST* pHost, int32_t nIz);
const char* Module_Hash  (HOST* pHost, int32_t nIz);
```

### Scene (reserved)

See SneezeSDK `docs/api/SCENE.md`. Declared but commented out in `sneeze.h` and
not yet implemented:

```c
bool Scene_Ambient_Get     (HOST* pHost, ...);
bool Scene_Ambient_Set     (HOST* pHost, ...);
bool Scene_Directional_Get (HOST* pHost, ...);
bool Scene_Directional_Set (HOST* pHost, ...);
bool Scene_Background_Get  (HOST* pHost, ...);
bool Scene_Background_Set  (HOST* pHost, ...);
```

---

## Rebuilding After Code Changes

There is no incremental build and no build cache. Every build is a single `emcc`
invocation that compiles all seven SDK sources plus your module and links them.
A full rebuild takes seconds, so just re-run the
[Quick Start](#quick-start) command whenever any of these change:

- your module source (`examples/cstool/src/module.c` or your own)
- any SDK source under `src/`
- `include/sneeze.h` or `include/sneeze_version.h`
- the sibling `SneezeSDK/include/sneeze_abi.h`

**Always redeploy after rebuilding.** A stale `.wasm` on the CDN is
indistinguishable from a code bug at load time - see
[Runtime initialization](#runtime-initialization).

---

## Versioning

Two versions travel with a module, on separate axes:

| Version | Declared in | Meaning | Moves when |
|---------|-------------|---------|------------|
| `SNEEZE_SDK_VERSION_*` | `include/sneeze_version.h` (this repo) | The release version of this C binding | This SDK cuts a release |
| `SNEEZE_ABI_VERSION` | `sneeze_abi.h` (sibling **SneezeSDK**) | The wire-framing version | The packet format breaks - never for adding a method |

### Reading it

`sneeze.h` pulls in `sneeze_version.h`, so a module needs no extra include:

```c
#include "sneeze.h"

void Instance_Open (HOST* pHost)
{
   Console_Log (pHost, Sdk_Version ());        // "0.3.0"

#if SNEEZE_SDK_VERSION_MAJOR >= 1
   // compile-time branch on the SDK release
#endif
}
```

`Sdk_Version` returns a string literal with static storage - do not free it.

### Setting it

The `VERSION` file at the repo root is the human-facing source of truth, and
`include/sneeze_version.h` mirrors it. **Bump both together when you cut a
release.** Two files rather than one is a deliberate trade: the numbers are
committed in a header so the bare `emcc` commands in [Quick Start](#quick-start)
compile with no configure step and no generated file.

Every macro is wrapped in `#ifndef`, so any build can override it:

```bash
emcc -DSNEEZE_SDK_VERSION_MAJOR=1 -DSNEEZE_SDK_VERSION_MINOR=2 -DSNEEZE_SDK_VERSION_PATCH=0 ...
```

`SNEEZE_SDK_VERSION_STRING` is derived from the three numbers, so overriding
them updates the string too. Override the string on its own only for a label
the numbers cannot spell (`"1.2.0-rc1"`); the numeric macros then keep their
existing values.

A `make` build does this for you - it reads `VERSION` and passes the three
numbers through, so it carries what the file says even if the header defaults
have drifted:

```bash
make version        # print the version in VERSION
make                # build with VERSION's numbers injected
```

CI can inject a version the same way without editing any file.

---

## Keeping the ABI in sync

This SDK has exactly one external input: `sneeze_abi.h` from the sibling
**SneezeSDK** repository. The two repositories move together, so keep them on
the same branch (normally `main`).

**The workflow after pulling either repo:**

```bash
cd ../SneezeSDK   && git pull origin main
cd ../SneezeSDK_C && git pull origin main
```

Verify from the **SneezeSDK_C** root that the header is present and current:

```bash
test -f ../SneezeSDK/include/sneeze_abi.h && echo "sneeze_abi.h present"
grep -q SNEEZE_ABI_MAP_SERVICE ../SneezeSDK/include/sneeze_abi.h && echo "ABI revision current"
```

A stale ABI fails at compile time with an error that does not mention versions.
The pattern to recognize: `sneeze.h` refers to a type the older `sneeze_abi.h`
has never heard of, and clang helpfully suggests a similarly-named older type.

```
sneeze.h:206:9: error: unknown type name 'SNEEZE_ABI_MAP_SERVICE';
                did you mean 'SNEEZE_ABI_MAPOBJECT'?
```

That is always "update `../SneezeSDK`", never "edit `sneeze.h`".

---

## How the Build Works

If you just want to build a module, [Quick Start](#quick-start) is all you need.
This section is for when something breaks.

### One compile, two repositories

There is no CMake project, no dependency graph, and no static library. A single
`emcc` invocation compiles and links:

1. **Seven SDK sources** from `src/` - the FFI packet writer, the JSON reader,
   the snapshot parser, the map-object builder, the typed subsystem surface, the
   MOMENT/clock surface, and the ABI exports.
2. **Your module source** - the one file that defines `Instance_Open` and any
   other lifecycle hooks.

Three include paths feed it: `include/` (this repo's `sneeze.h`), `src/` (the
SDK's internal headers), and `../../../SneezeSDK/include` (the ABI header). Only
the third crosses a repository boundary.

### The moving parts

- **`include/sneeze.h`** - the public header, and the only one a module includes. Declares every function in [Function reference](#function-reference) and typedefs `HOST`, `SNEEZE_MAP_SERVICE`, and `SNEEZE_MOMENT`.
- **`include/sneeze_version.h`** - the `SNEEZE_SDK_VERSION_*` macros, pulled in by `sneeze.h`. Every macro is `#ifndef`-guarded so a `-D` on the command line wins; see [Versioning](#versioning).
- **`src/sneeze_ffi.c` / `.h`** - the single host import (`Sneeze.Call`) and the packet writer that feeds it. Builds an 8-byte header (`wType`, `wMethod`, `dwSize`) plus little-endian scalar fields; strings and blobs travel as `(offset, length)` pairs into guest memory, never inlined.
- **`src/sneeze_objects.c`** - the typed subsystem surface (CONSOLE, STORAGE, DATA, SERVICES, FABRIC, NODE). Each function packs and sends the matching packet.
- **`src/sneeze_mapobject.c`** - the 528-byte `SNEEZE_ABI_MAPOBJECT` wire struct and its builder. The one payload that stays raw binary rather than field-serialized.
- **`src/sneeze_moment.c`** - the MOMENT struct plus the CHRONO, PERFORMANCE, and TIMER surfaces.
- **`src/sneeze_snapshot.c` / `.h`** - parses the Open snapshot JSON once, privately, into an owned store before `Instance_Open` runs. Every field is defaulted, so a missing or partial blob yields empty values rather than a failure.
- **`src/sneeze_json.c` / `.h`** - a tiny dependency-free JSON reader used only by the snapshot parser. C has no standard JSON facility and the backend is a private detail, not part of the ABI.
- **`src/sneeze_instance.c`** - the seven raw ABI exports, the weak `Instance_*` defaults, the per-fabric `HOST` registry, the `Notify` event decoder, and `Runtime_Init`.

### Runtime initialization

Emscripten emits this as a **reactor** module: it has no `main`, and its C
runtime - including the `emmalloc` heap - is set up by `__wasm_call_ctors`,
which is normally run by the emitted `_initialize` export. The Sneeze engine
drives the module only through the seven lifecycle exports and **never calls
`_initialize`**, so the SDK runs the constructors itself on the first entry to
any ABI export (see `Runtime_Init` in `src/sneeze_instance.c`). The host
therefore never needs to call `_initialize`.

This is load-bearing. If a module reaches `Open` (or any export) with the
constructors not yet run, the first heap allocation reads an uninitialized
allocator, pulls a null region, and traps with `out of bounds memory access` at
wasm address `0xfffffffc`. If you hit that trap on load, the deployed `.wasm` is
a stale or mis-built artifact: rebuild from the current SDK sources (which
include `Runtime_Init`) and redeploy.

---

## Directory Layout

```
SneezeSDK_C/
+-- README.md
+-- LICENSE                     Apache 2.0
+-- VERSION                     SDK release version - source of truth (see Versioning)
+-- Makefile                    Optional emcc wrapper; injects VERSION at build time
+-- .gitignore
+-- include/
|   +-- sneeze.h                THE public header - the only one a module includes
|   +-- sneeze_version.h        SNEEZE_SDK_VERSION_* macros, mirroring VERSION
+-- src/                        SDK implementation (all seven compiled into every module)
|   +-- sneeze_ffi.c/.h         Sneeze.Call import + packet writer
|   +-- sneeze_json.c/.h        Minimal JSON reader (private; snapshot parsing only)
|   +-- sneeze_snapshot.c/.h    Open-snapshot parse + the Location_/Resource_/... getters
|   +-- sneeze_mapobject.c      528-byte MAPOBJECT wire struct + builder
|   +-- sneeze_objects.c        CONSOLE / STORAGE / DATA / SERVICES / FABRIC / NODE
|   +-- sneeze_moment.c         MOMENT / CHRONO / PERFORMANCE / TIMER
|   +-- sneeze_instance.c       The 7 ABI exports, HOST registry, Notify decode, Runtime_Init
+-- examples/
    +-- cstool/                 The "single stool" fabric - smallest complete example
        +-- cwasm.json          The fabric (the scene, as data)
        +-- src/module.c        The guest module source
        +-- assets/Stool.glb    The 3D model
        |
        |   --- Generated at build time ---
        +-- wasm/
            +-- module_c.wasm   The compiled module
```

The sibling **SneezeSDK** repository (not shown above, and not a submodule of
this one) must sit in the same parent directory and supply
`include/sneeze_abi.h`. See [SneezeSDK (ABI header)](#sneezesdk-abi-header).

---

## Dependencies

This SDK has **no third-party runtime dependencies**. Nothing is fetched, no
package manager is involved, and the JSON reader is written in-tree
(`src/sneeze_json.c`) precisely so the SDK stays dependency free.

| Dependency | Ref | Repository | Purpose |
|------------|-----|------------|---------|
| SneezeSDK | `main` (branch) | [MetaversalCorp/SneezeSDK](https://github.com/MetaversalCorp/SneezeSDK) | The canonical ABI header `sneeze_abi.h` - the single guest/host contract. Compile-time only; cloned as a **sibling directory**, not vendored or submoduled. |
| Emscripten SDK | latest | [emscripten-core/emsdk](https://github.com/emscripten-core/emsdk) | The `emcc` toolchain. Build-time only. |

The one **runtime** dependency is the host itself: the module imports
`Sneeze.Call`, which the Sneeze engine supplies at instantiation.

---

## Troubleshooting

| Problem | Likely cause | Fix |
|---------|-------------|-----|
| `emcc: command not found` | emsdk not activated in this shell | `source <path-to-emsdk>/emsdk_env.sh` (Linux/macOS) or run `emsdk_env.ps1` / `emsdk_env.bat` (Windows). Persist it in your shell profile. |
| `./emcc -v` fails ("No such file", "not found") | There is no `emcc` in the emsdk root | Use the plain command `emcc -v` after sourcing `emsdk_env`. The real binary lives under `emsdk/upstream/emscripten/`. |
| `./emsdk activate latest` reports `tool is not installed and therefore cannot be activated` | You skipped the install step | Run `./emsdk install latest` first, wait for it to finish, then activate. |
| `emsdk requires python 3.10 or above` (shows 3.9.6 from Xcode) | `python3` resolves to Xcode's old interpreter | Put Homebrew ahead on PATH: `export PATH="/opt/homebrew/bin:$PATH"`, or set `export EMSDK_PYTHON="$(brew --prefix python@3.14)/bin/python3"`. |
| `brew` fails: `Cannot install under Rosetta 2 in ARM default prefix` | Terminal is running under Rosetta against the ARM Homebrew prefix | Use a native ARM terminal, or prefix the command: `arch -arm64 brew install python@3.14`. |
| `emcc: error: ../../src/sneeze_ffi.c: No such file or directory` | You ran the build from the wrong directory | `cd examples/cstool` first. Every path in the command is relative to that folder. |
| `fatal error: 'sneeze_abi.h' file not found` | The sibling **SneezeSDK** clone is missing or the `-I` path is wrong | Clone `SneezeSDK` next to `SneezeSDK_C`, then confirm: `test -f ../SneezeSDK/include/sneeze_abi.h`. |
| Only `sneeze.h` in `include/` | Not a problem | Correct by design. `sneeze_abi.h` is never copied into this repo; `-I.../SneezeSDK/include` locates it. |
| `unknown type name 'SNEEZE_ABI_MAP_SERVICE'; did you mean 'SNEEZE_ABI_MAPOBJECT'?` | Your **SneezeSDK** clone is older than this SDK | `cd ../SneezeSDK && git pull origin main`. See [Keeping the ABI in sync](#keeping-the-abi-in-sync). |
| PowerShell: the command splits and errors on `-I..` | `^` is the `cmd` continuation character, not PowerShell's | Use the single-line PowerShell form, or `` ` `` at the end of each line. |
| `wasm\module_c.wasm: No such file or directory` at link time | The `wasm/` output folder does not exist | `mkdir -p wasm` (bash) or `New-Item -ItemType Directory -Force wasm` (PowerShell). |
| Engine logs `Open trapped ... out of bounds memory access` at `0xfffffffc` | The deployed module never ran `__wasm_call_ctors`, so the allocator is uninitialized on the first `malloc` | The artifact is stale or mis-built. Rebuild from current sources (which include `Runtime_Init`) and redeploy. See [Runtime initialization](#runtime-initialization). |
| Engine logs `Failed to load WASM: <url>` | Fetch succeeded but instantiation or `Open` failed | Read the preceding log line - it usually carries the actual trap. Confirm the URL serves the freshly built file. |
| Black screen instead of the model | The fabric loaded a module that creates no geometry | Only modules calling `Fabric_Node_*` draw anything. Check `cwasm.json` points at `module_c.wasm`. |
| `cwasm.json` seems to ignore a module URL | Two `sUrl` keys inside one `Modules` object - JSON keeps only the last | Use one object per module in the `Modules` array. See [The fabric](#the-fabric). |
| Module loads but the model is missing | `assets/Stool.glb` not deployed at the path the module references | `MapObject_Reference` is relative to the fabric; keep `assets/` beside `cwasm.json` on the server. |

---

## License

Apache License 2.0 - see `LICENSE` and the header of each source file.
