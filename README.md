# SneezeC

Sneeze C Api - the guest-side C SDK for Sneeze WASM modules, built with
Emscripten. It is the ergonomic C binding over the canonical ABI
(`sneeze_abi.h`), mirroring the Rust SDK function for function.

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

void Instance_Open (HFABRIC twFabricIx)
{
   HMAPOBJECT pRoot = MapObject_Physical ();
   HNODE      qwNode;

   Console_Log (twFabricIx, "hello from wasm");

   MapObject_Name      (pRoot, "Stool");
   MapObject_Reference (pRoot, "assets/Stool.glb");

   qwNode = Scene_Node_Root (twFabricIx, pRoot);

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
   "Services": [],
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

You need an activated [emsdk](https://emscripten.org) (so `emcc` is on `PATH`).
This example is built together with the SDK sources into one standalone WASM
module. The ABI header (`sneeze_abi.h`) comes from the sibling `SneezeSDK` repo;
the command below assumes the two repos sit side by side (`C:\Dev\RP1\SneezeSDK`
and `C:\Dev\RP1\SneezeSDK_C`).

From an emsdk-activated shell, run the command from `examples/cstool`. `emcc` is
the same on every platform; only the shell's line-continuation character differs
(`^` on Windows `cmd`, `\` on macOS/Linux). In PowerShell, use one line (or `` ` ``
at the end of each line); `^` does not continue lines.

Windows (PowerShell, from `examples/cstool`):

```powershell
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

macOS / Linux (`bash`):

```bash
emcc -std=c11 -Os -Wno-address-of-packed-member \
     -I../../include -I../../src -I../../../SneezeSDK/include \
     -sSTANDALONE_WASM -sWASM_BIGINT --no-entry \
     -sERROR_ON_UNDEFINED_SYMBOLS=0 -sMALLOC=emmalloc \
     ../../src/sneeze_ffi.c ../../src/sneeze_json.c ../../src/sneeze_snapshot.c \
     ../../src/sneeze_mapobject.c ../../src/sneeze_objects.c ../../src/sneeze_moment.c ../../src/sneeze_instance.c \
     src/module.c -o wasm/module_c.wasm
```

Both write `wasm/module_c.wasm`. Key flags:

- `-I..\..\include` finds `sneeze.h`; `-I..\..\src` finds the SDK's internal
  headers; `-I..\..\..\SneezeSDK\include` finds the ABI header `sneeze_abi.h`.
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
