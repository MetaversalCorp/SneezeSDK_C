// Copyright 2026 Metaversal Corporation
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

// The seven raw ABI exports the engine looks up by name, and the memory + event
// plumbing behind them. Each lifecycle export forwards to an Instance_* hook;
// those have do-nothing weak defaults here, so a module overrides only what it
// uses (the C twin of the Rust INSTANCE trait defaults + instance! macro). Alloc
// and Free let the host place bytes into guest memory (the Open snapshot, and
// later event packets); Notify is the host -> guest event entry point (inert
// until node events land).

#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#include "sneeze.h"
#include "sneeze_abi.h"
#include "sneeze_snapshot.h"

// ---------------------------------------------------------------------------
// Runtime init. Emscripten puts C runtime setup (including emmalloc) in
// __wasm_call_ctors / _initialize. The engine uses only the ABI exports, so
// the SDK runs the constructors once on first entry to any export.
// ---------------------------------------------------------------------------

extern void __wasm_call_ctors (void);

static void Runtime_Init (void)
{
   static bool bReady = false;

   if (!bReady)
   {
      bReady = true;
      __wasm_call_ctors ();
   }
}

// --- Lifecycle hooks: weak defaults, overridden by the module. ---

__attribute__ ((weak)) void Instance_Init     (void)               {                     }
__attribute__ ((weak)) void Instance_Open      (HFABRIC twFabricIx) { (void) twFabricIx;  }
__attribute__ ((weak)) void Instance_Close     (HFABRIC twFabricIx) { (void) twFabricIx;  }
__attribute__ ((weak)) void Instance_Shutdown  (void)               {                     }

__attribute__ ((weak)) void Instance_Timer (HFABRIC twFabricIx, uint64_t twTimerIx, uint64_t qwParam)
{
   (void) twFabricIx;
   (void) twTimerIx;
   (void) qwParam;
}

// --- Memory + event exports. ---

__attribute__ ((export_name ("Alloc")))
int32_t Sneeze_Export_Alloc (int32_t nSize)
{
   int32_t nOffset = 0;

   Runtime_Init ();

   if (nSize > 0)
   {
      void* pByte = malloc ((size_t) nSize);

      nOffset = (int32_t) (uint32_t) (uintptr_t) pByte;
   }

   return nOffset;
}

__attribute__ ((export_name ("Free")))
void Sneeze_Export_Free (int32_t nOffset, int32_t nSize)
{
   (void) nSize;

   Runtime_Init ();

   if (nOffset != 0)
   {
      free ((void*) (uintptr_t) (uint32_t) nOffset);
   }
}

// Decode a host -> guest Notify packet and dispatch to the matching Instance_*
// hook, so a module only ever sees a typed event. Unknown events are inert
// (forward-compatible: a new host event an old module has no hook for is
// silently dropped). Today the one event is TIMER_FIRED.
__attribute__ ((export_name ("Notify")))
int64_t Sneeze_Export_Notify (int32_t nOffset, int32_t nSize)
{
   Runtime_Init ();

   // Header is 8 bytes (wType u16, wMethod u16, dwSize u32); payload follows.
   if (nOffset != 0  &&  nSize >= 8)
   {
      const uint8_t* aByte   = (const uint8_t*) (uintptr_t) (uint32_t) nOffset;
      uint16_t       wType   = 0;
      uint16_t       wMethod = 0;

      memcpy (&wType,   aByte + 0, 2);
      memcpy (&wMethod, aByte + 2, 2);

      if (wType == kSNEEZE_ABI_TYPE_TIMER  &&  wMethod == kSNEEZE_ABI_METHOD_TIMER_FIRED  &&  nSize >= 8 + 24)
      {
         const uint8_t* aPayload = aByte + 8;
         uint64_t       twFabricIx = 0;
         uint64_t       twTimerIx  = 0;
         uint64_t       qwParam    = 0;

         memcpy (&twFabricIx, aPayload +  0, 8);
         memcpy (&twTimerIx,  aPayload +  8, 8);
         memcpy (&qwParam,    aPayload + 16, 8);

         Instance_Timer ((HFABRIC) twFabricIx, twTimerIx, qwParam);
      }
   }

   return 0;
}

// --- Lifecycle exports. ---

__attribute__ ((export_name ("Init"), noinline))
void Sneeze_Export_Init (void)
{
   Runtime_Init ();
   Instance_Init ();
}

__attribute__ ((export_name ("Open")))
void Sneeze_Export_Open (uint64_t twFabricIx, int32_t nOffset, int32_t nSize)
{
   Runtime_Init ();
   Snapshot_Load (nOffset, nSize);
   Instance_Open ((HFABRIC) twFabricIx);
}

__attribute__ ((export_name ("Close")))
void Sneeze_Export_Close (uint64_t twFabricIx)
{
   Runtime_Init ();
   Instance_Close ((HFABRIC) twFabricIx);
}

__attribute__ ((export_name ("Shutdown"), noinline))
void Sneeze_Export_Shutdown (void)
{
   Runtime_Init ();
   Instance_Shutdown ();
}
