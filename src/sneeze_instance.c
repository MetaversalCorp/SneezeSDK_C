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
// until node events land). getSDKVersion lives here too, as the SDK's own
// identity rather than any one subsystem's.

#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#include "sneeze.h"
#include "sneeze_abi.h"
#include "sneeze_snapshot.h"

// ---------------------------------------------------------------------------
// SDK version. A compile-time constant from sneeze_version.h, handed out as a
// function so a module can log it without stringifying the macros itself.
// ---------------------------------------------------------------------------

const char* getSDKVersion (void)
{
   return SNEEZE_SDK_VERSION_STRING;
}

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

// ---------------------------------------------------------------------------
// HOST registry - one persistent HOST per fabric, keyed by fabric index. The
// Open export acquires it (creating on first use); callbacks find it; the Close
// export releases it. Each HOST is heap-allocated so its address stays stable as
// fabrics come and go. Single-threaded wasm, so the static array is sound. One
// WASM instance can serve several fabrics, so several HOSTs may be live at once.
// ---------------------------------------------------------------------------

static HOST**  g_apHost     = NULL;
static int32_t g_nHostCount = 0;
static int32_t g_nHostCap   = 0;

static HOST* Host_Find (uint64_t twFabricIx)
{
   HOST* pResult = NULL;

   for (int32_t nIz = 0; nIz < g_nHostCount; nIz++)
   {
      if (g_apHost[nIz]->twFabricIx == twFabricIx)
      {
         pResult = g_apHost[nIz];
         break;
      }
   }

   return pResult;
}

static HOST* Host_Acquire (uint64_t twFabricIx)
{
   HOST* pResult = Host_Find (twFabricIx);

   if (pResult == NULL)
   {
      HOST* pHost = (HOST*) malloc (sizeof (HOST));

      if (pHost != NULL)
      {
         pHost->twFabricIx = twFabricIx;

         if (g_nHostCount == g_nHostCap)
         {
            int32_t nCap   = (g_nHostCap == 0) ? 4 : g_nHostCap * 2;
            HOST**  apGrow = (HOST**) realloc (g_apHost, (size_t) nCap * sizeof (HOST*));

            if (apGrow != NULL)
            {
               g_apHost   = apGrow;
               g_nHostCap = nCap;
            }
         }

         if (g_nHostCount < g_nHostCap)
         {
            g_apHost[g_nHostCount++] = pHost;
            pResult                  = pHost;
         }
         else
         {
            free (pHost);
         }
      }
   }

   return pResult;
}

static void Host_Release (uint64_t twFabricIx)
{
   for (int32_t nIz = 0; nIz < g_nHostCount; nIz++)
   {
      if (g_apHost[nIz]->twFabricIx == twFabricIx)
      {
         free (g_apHost[nIz]);

         g_apHost[nIz] = g_apHost[g_nHostCount - 1];
         g_nHostCount--;
         break;
      }
   }
}

// --- Lifecycle hooks: weak defaults, overridden by the module. ---

__attribute__ ((weak)) void Instance_Init     (void)         {               }
__attribute__ ((weak)) void Instance_Open      (HOST* pHost)  { (void) pHost; }
__attribute__ ((weak)) void Instance_Close     (HOST* pHost)  { (void) pHost; }
__attribute__ ((weak)) void Instance_Shutdown  (void)         {               }

__attribute__ ((weak)) void Instance_Timer (HOST* pHost, uint64_t twTimerIx, uint64_t qwParam)
{
   (void) pHost;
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

         HOST* pHost = Host_Find (twFabricIx);

         if (pHost != NULL)
         {
            Instance_Timer (pHost, twTimerIx, qwParam);
         }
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

   HOST* pHost = Host_Acquire (twFabricIx);

   if (pHost != NULL)
   {
      Instance_Open (pHost);
   }
}

__attribute__ ((export_name ("Close")))
void Sneeze_Export_Close (uint64_t twFabricIx)
{
   Runtime_Init ();

   HOST* pHost = Host_Find (twFabricIx);

   if (pHost != NULL)
   {
      Instance_Close (pHost);
   }

   Host_Release (twFabricIx);
}

__attribute__ ((export_name ("Shutdown"), noinline))
void Sneeze_Export_Shutdown (void)
{
   Runtime_Init ();
   Instance_Shutdown ();
}
