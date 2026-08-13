# SneezeSDK_C

Sneeze C API - the guest-side C SDK for Sneeze WASM modules, built with
Emscripten. It is the ergonomic C binding over the canonical ABI
(`sneeze_abi.h`), mirroring the Rust SDK function for function.

---

## Prerequisites

You need the following installed before building. Open a terminal and check each one:

| Tool | Purpose | Check command | Minimum version |
|------|---------|---------------|-----------------|
| **Git** | Clones this repo and the sibling ABI repo | `git --version` | any |
| **Emscripten SDK** | Provides `emcc` to compile guest WASM | `emcc --version` | any recent [emsdk](https://emscripten.org) install |
| **SneezeSDK** (sibling clone) | Supplies the canonical ABI header `sneeze_abi.h` | From **this repo's root**: `test -f ../SneezeSDK/include/sneeze_abi.h` (Linux/macOS) or `dir ..\SneezeSDK\include\sneeze_abi.h` (Windows) | same `main` revision as this repo and your engine |

If every check succeeds, skip ahead to [Compiling it](#compiling-it). Otherwise, install what is missing:

**Note:** `include/` in **this** repo holds only `sneeze.h`. Do not copy `sneeze_abi.h`
here - the compiler finds it via `-I.../SneezeSDK/include`.

---

### Git

- **Windows:** Download from [git-scm.com](https://git-scm.com/). Accept defaults. When asked about PATH, choose **Git from the command line and also from 3rd-party software.**
- **Linux:** `sudo apt install git` (Debian/Ubuntu) or `sudo dnf install git` (Fedora)
- **macOS:** `xcode-select --install`

---

### Emscripten SDK

Emscripten is the only compiler toolchain used here. The build invokes `emcc` directly (not CMake).

- **All platforms:** Follow [Emscripten download and install](https://emscripten.org/docs/getting_started/downloads.html). Clone `emsdk`, then run **`./emsdk install latest`** (downloads the toolchain - required before activate), **`./emsdk activate latest`**, and load the environment into your shell.
- **Linux / macOS:** After activate, run `source /path/to/emsdk/emsdk_env.sh` in every new terminal, then use **`emcc -v`** (not `./emcc` from inside the emsdk folder).
- **Windows:** After activate, use **emsdk_env.bat** (cmd) or **emsdk_env.ps1** (PowerShell) in the shell where you run `emcc`, or add the activated SDK to PATH permanently as the emsdk docs describe.

Close and reopen your terminal after the first install/activate so `emcc --version` prints a version.

If `./emsdk activate latest` reports a tool is **not installed**, run `./emsdk install latest` first.

---

### SneezeSDK (ABI header)

This repo does not vendor `sneeze_abi.h`. Clone the **SneezeSDK** repository **beside**
this tree (same parent directory), not inside it:

```
RP1/                          (or Dev/RP1/, Linux/RP1/, etc.)
+-- SneezeSDK/                <-- canonical ABI (include/sneeze_abi.h)
+-- SneezeSDK_C/              <-- this repo (include/sneeze.h only)
    +-- examples/cstool/      <-- run emcc from here
```

Example layouts:

- Windows: `C:\Dev\RP1\SneezeSDK` next to `C:\Dev\RP1\SneezeSDK_C`
- WSL: `/mnt/c/Linux/RP1/SneezeSDK` next to `/mnt/c/Linux/RP1/SneezeSDK_C`

Clone (once):

```bash
cd /path/to/parent          # e.g. /mnt/c/Linux/RP1
git clone https://github.com/MetaversalCorp/SneezeSDK.git SneezeSDK
```

Keep **SneezeSDK** and **SneezeSDK_C** on the same branch (usually `main`). After
pulling either repo, update the sibling:

```bash
cd ../SneezeSDK && git pull origin main
cd ../SneezeSDK_C && git pull origin main
```

Verify the ABI matches what this SDK expects (from the **SneezeSDK_C** root):

```bash
test -f ../SneezeSDK/include/sneeze_abi.h && echo "sneeze_abi.h OK"
grep -q SNEEZE_ABI_MAP_SERVICE ../SneezeSDK/include/sneeze_abi.h && echo "ABI revision OK"
```

If the second check fails, your **SneezeSDK** clone is too old (`git pull origin main`
in `../SneezeSDK`). A stale ABI produces errors such as `unknown type name
'SNEEZE_ABI_MAP_SERVICE'` even when `-I.../SneezeSDK/include` is correct.

**SneezeSDK_CS** and **Sneeze** are different trees - they do not supply `sneeze_abi.h`
for this build.

The `-I` path in [Compiling it](#compiling-it) must reach `include/sneeze_abi.h` in
that **SneezeSDK** clone.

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
      Node_Scale (qwNode, 2.0);
   }

   MapObject_Free (pRoot);
}
```

You never write the raw ABI exports (`Alloc`, `Free`, `Open`, ...) - linking the
SDK sources provides them and routes `Open` to your `Instance_Open`.

### The fabric

`cwasm.json` is the scene as data. It names the container, lists the one module
to run, and carries an (empty here) `Data` block:

```json
{
   "Container": "example-cwasm",
   "Services": {},
   "Modules": [
      { "sUrl": "wasm/module_c.wasm" }
   ],
   "Data": {}
}
```

The engine loads `wasm/module_c.wasm`, which runs the code above to build the
scene. The model address in the module (`assets/Stool.glb`) is relative to the
fabric, so `Stool.glb` sits under `assets/` beside `cwasm.json`.

## Compiling it

This example is built together with the SDK sources into one standalone WASM
module. Complete [Prerequisites](#prerequisites) first (activated emsdk, sibling
`SneezeSDK` for `sneeze_abi.h`). The commands below assume the two repos sit
side by side (`C:\Dev\RP1\SneezeSDK` and `C:\Dev\RP1\SneezeSDK_C`).

From an emsdk-activated shell, **`cd` into `examples/cstool`** and create the output
folder if needed (`mkdir -p wasm` on Linux/macOS). The paths in the commands below
are relative to that directory - running `emcc` from the repo root will fail with
**No such file or directory** on the source files.

`emcc` is the same on every platform; only the shell's line-continuation character
differs (`^` on Windows `cmd`, `\` on macOS/Linux). In PowerShell, use one line (or
`` ` `` at the end of each line); `^` does not continue lines.

The build produces one **`wasm/module_c.wasm`** artifact. WASM is portable - the
same file runs on Windows, macOS, and Linux hosts.

Windows (PowerShell, from `examples/cstool`):

```powershell
New-Item -ItemType Directory -Force wasm | Out-Null
emcc -std=c11 -Os -Wno-address-of-packed-member -I..\..\include -I..\..\src -I..\..\..\SneezeSDK\include -sSTANDALONE_WASM -sWASM_BIGINT --no-entry -sERROR_ON_UNDEFINED_SYMBOLS=0 -sMALLOC=emmalloc ..\..\src\sneeze_ffi.c ..\..\src\sneeze_json.c ..\..\src\sneeze_snapshot.c ..\..\src\sneeze_mapobject.c ..\..\src\sneeze_objects.c ..\..\src\sneeze_moment.c ..\..\src\sneeze_instance.c src\module.c -o wasm\module_c.wasm
```

Windows (`cmd`):

```bat
emcc -std=c11 -Os -Wno-address-of-packed-member ^
     -I..\..\include -I..\..\src -I..\..\..\SneezeSDK\include ^
     -sSTANDALONE_WASM -sWASM_BIGINT --no-entry ^
     -sERROR_ON_UNDEFINED_SYMBOLS=0 -sMALLOC=emmalloc ^
     ..\..\src\sneeze_ffi.c ..\..\src\sneeze_json.c ..\..\src\sneeze_snapshot.c ^
     ..\..\src\sneeze_mapobject.c ..\..\src\sneeze_objects.c ..\..\src\sneeze_moment.c ..\..\src\sneeze_instance.c ^
     src\module.c -o wasm\module_c.wasm
```

macOS / Linux (`bash`, from `examples/cstool`):

One line:

```bash
mkdir -p wasm && emcc -std=c11 -Os -Wno-address-of-packed-member -I../../include -I../../src -I../../../SneezeSDK/include -sSTANDALONE_WASM -sWASM_BIGINT --no-entry -sERROR_ON_UNDEFINED_SYMBOLS=0 -sMALLOC=emmalloc ../../src/sneeze_ffi.c ../../src/sneeze_json.c ../../src/sneeze_snapshot.c ../../src/sneeze_mapobject.c ../../src/sneeze_objects.c ../../src/sneeze_moment.c ../../src/sneeze_instance.c src/module.c -o wasm/module_c.wasm
```

Or split across lines:

```bash
mkdir -p wasm
emcc -std=c11 -Os -Wno-address-of-packed-member \
     -I../../include -I../../src -I../../../SneezeSDK/include \
     -sSTANDALONE_WASM -sWASM_BIGINT --no-entry \
     -sERROR_ON_UNDEFINED_SYMBOLS=0 -sMALLOC=emmalloc \
     ../../src/sneeze_ffi.c ../../src/sneeze_json.c ../../src/sneeze_snapshot.c \
     ../../src/sneeze_mapobject.c ../../src/sneeze_objects.c ../../src/sneeze_moment.c ../../src/sneeze_instance.c \
     src/module.c -o wasm/module_c.wasm
```

Both write `wasm/module_c.wasm`. Key flags:

- `-I../../include` finds `sneeze.h` (this repo); `-I../../src` finds the SDK's
  internal headers; `-I../../../SneezeSDK/include` finds the sibling ABI header
  `sneeze_abi.h`.
- `-sWASM_BIGINT` keeps the ABI's `i64` values (fabric handle, node index, the
  `Call` return) native across the boundary instead of splitting them.
- `--no-entry` / `-sSTANDALONE_WASM` build a reactor module with no `main`; the
  engine drives it through the exported lifecycle symbols.
- `-sERROR_ON_UNDEFINED_SYMBOLS=0` leaves `Sneeze.Call` as an import the host
  supplies.

The result imports only `Sneeze.Call` and exports `Alloc`, `Free`, `Notify`,
`Init`, `Open`, `Close`, and `Shutdown`. Inspect it with a WASM disassembler
(for example `wasm-dis wasm/module_c.wasm`) to confirm.

### Runtime initialization

Emscripten emits this as a reactor module: it has no `main`, and its C runtime -
including the `emmalloc` heap - is set up by `__wasm_call_ctors`, which is
normally run by the emitted `_initialize` export. The Sneeze engine drives the
module only through the lifecycle exports and does not call `_initialize`, so the
SDK runs the constructors itself on the first entry to any ABI export (see
`Runtime_Init` in `src/sneeze_instance.c`). The host therefore never needs to
call `_initialize`.

This is load-bearing. If a module reaches `Open` (or any export) with the
constructors not yet run, the first heap allocation reads an uninitialized
allocator, pulls a null region, and traps with `out of bounds memory access` at
wasm address `0xfffffffc`. If you hit that trap on load, the deployed `.wasm` is
a stale or mis-built artifact: rebuild from the current SDK sources (which
include `Runtime_Init`) and redeploy.

## Running it

The finished metaverse browser loads a fabric from the network, not from local
disk. Upload `cwasm.json`, `wasm/module_c.wasm`, and `assets/Stool.glb` to a web
server (keeping the same relative layout), then open the fabric's URL in the
Artemis browser. See the SneezeDoc `examples/CWasm` walkthrough for the full
deploy-and-load steps.
