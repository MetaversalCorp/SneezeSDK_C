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

#include "sneeze.h"
#include "sneeze_snapshot.h"

// --- Lifecycle hooks: weak defaults, overridden by the module. ---

__attribute__ ((weak)) void Instance_Init     (void)               {                     }
__attribute__ ((weak)) void Instance_Open      (HFABRIC twFabricIx) { (void) twFabricIx;  }
__attribute__ ((weak)) void Instance_Close     (HFABRIC twFabricIx) { (void) twFabricIx;  }
__attribute__ ((weak)) void Instance_Shutdown  (void)               {                     }

// --- Memory + event exports. ---

__attribute__ ((export_name ("Alloc")))
int32_t Sneeze_Export_Alloc (int32_t nSize)
{
   int32_t nOffset = 0;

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

   if (nOffset != 0)
   {
      free ((void*) (uintptr_t) (uint32_t) nOffset);
   }
}

__attribute__ ((export_name ("Notify")))
int64_t Sneeze_Export_Notify (int32_t nOffset, int32_t nSize)
{
   (void) nOffset;
   (void) nSize;

   return 0;
}

// --- Lifecycle exports. ---

__attribute__ ((export_name ("Init")))
void Sneeze_Export_Init (void)
{
   Instance_Init ();
}

__attribute__ ((export_name ("Open")))
void Sneeze_Export_Open (uint64_t twFabricIx, int32_t nOffset, int32_t nSize)
{
   Snapshot_Load (nOffset, nSize);
   Instance_Open ((HFABRIC) twFabricIx);
}

__attribute__ ((export_name ("Close")))
void Sneeze_Export_Close (uint64_t twFabricIx)
{
   Instance_Close ((HFABRIC) twFabricIx);
}

__attribute__ ((export_name ("Shutdown")))
void Sneeze_Export_Shutdown (void)
{
   Instance_Shutdown ();
}
