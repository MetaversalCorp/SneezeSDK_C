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
// until node events land). Sdk_Version lives here too, as the SDK's own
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

const char* Sdk_Version (void)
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

__attribute__ ((weak)) void Instance_Request (HOST* pHost, HREQUEST pRequest, bool bSuccess)
{
   (void) pHost;
   (void) pRequest;
   (void) bSuccess;
}

__attribute__ ((weak)) void Instance_Socket_Opened (HOST* pHost, HSOCKET pSocket)
{
   (void) pHost;
   (void) pSocket;
}

__attribute__ ((weak)) void Instance_Socket_Received (HOST* pHost, HSOCKET pSocket, bool bBinary, int64_t nSize)
{
   (void) pHost;
   (void) pSocket;
   (void) bBinary;
   (void) nSize;
}

__attribute__ ((weak)) void Instance_Socket_Failed (HOST* pHost, HSOCKET pSocket)
{
   (void) pHost;
   (void) pSocket;
}

__attribute__ ((weak)) void Instance_Socket_Closed (HOST* pHost, HSOCKET pSocket, int32_t nCode, bool bClean)
{
   (void) pHost;
   (void) pSocket;
   (void) nCode;
   (void) bClean;
}

__attribute__ ((weak)) void Instance_Io_Opened (HOST* pHost, HIO pIo)
{
   (void) pHost;
   (void) pIo;
}

__attribute__ ((weak)) void Instance_Io_Received (HOST* pHost, HIO pIo, bool bBinary, int64_t nSize)
{
   (void) pHost;
   (void) pIo;
   (void) bBinary;
   (void) nSize;
}

__attribute__ ((weak)) void Instance_Io_Failed (HOST* pHost, HIO pIo)
{
   (void) pHost;
   (void) pIo;
}

__attribute__ ((weak)) void Instance_Io_Closed (HOST* pHost, HIO pIo, int32_t nCode, bool bClean)
{
   (void) pHost;
   (void) pIo;
   (void) nCode;
   (void) bClean;
}

__attribute__ ((weak)) void Instance_Io_Acked (HOST* pHost, HIO pIo, uint64_t qwParam, int64_t nSize)
{
   (void) pHost;
   (void) pIo;
   (void) qwParam;
   (void) nSize;
}

__attribute__ ((weak)) void Instance_Search_Query (HOST* pHost, uint64_t twQueryIx, enum eSNEEZE_ABI_SEARCH_STAGE eStage, const char* sText)
{
   (void) eStage;
   (void) sText;

   Search_Done (pHost, twQueryIx);
}

__attribute__ ((weak)) void Instance_Search_Cancel (HOST* pHost, uint64_t twQueryIx)
{
   (void) pHost;
   (void) twQueryIx;
}

__attribute__ ((weak)) void Instance_Search_Action (HOST* pHost, const char* sId, const char* sData)
{
   (void) pHost;
   (void) sId;
   (void) sData;
}

__attribute__ ((weak)) void Instance_Copresence_Focus (HOST* pHost, bool bFocus)
{
   (void) pHost;
   (void) bFocus;
}

__attribute__ ((weak)) void Instance_Copresence_Event (HOST* pHost, const char* sId, const char* sJson)
{
   (void) pHost;
   (void) sId;
   (void) sJson;
}

__attribute__ ((weak)) void Instance_Copresence_Sound (HOST* pHost, uint64_t twSoundIx, bool bAccepted)
{
   (void) pHost;
   (void) twSoundIx;
   (void) bAccepted;
}

#ifdef TEMPORARY_DIGIT_KEYS
__attribute__ ((weak)) void Instance_Key (HOST* pHost, int nDigit)
{
   (void) pHost;
   (void) nDigit;
}
#endif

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

// A NUL-terminated copy of a packet's text, or NULL when the packet is too short
// to hold it. The caller frees it.
static char* Packet_Text (const uint8_t* aByte, uint64_t nSize, uint64_t nOffset, uint64_t nLength)
{
   char* sResult = NULL;

   if (nOffset <= nSize  &&  nLength <= nSize - nOffset)
   {
      sResult = (char*) malloc ((size_t) nLength + 1);

      if (sResult != NULL)
      {
         memcpy (sResult, aByte + nOffset, (size_t) nLength);
         sResult[nLength] = '\0';
      }
   }

   return sResult;
}

static void Notify_Search (uint16_t wMethod, const uint8_t* aPayload, uint64_t nSize)
{
   uint64_t aqwField[4] = { 0, 0, 0, 0 };
   uint64_t nField      = (wMethod == kSNEEZE_ABI_METHOD_SEARCH_QUERY) ? 4 : (wMethod == kSNEEZE_ABI_METHOD_SEARCH_ACTION) ? 3 : 2;

   if (nSize >= nField * 8)
   {
      memcpy (aqwField, aPayload, (size_t) nField * 8);

      HOST* pHost = Host_Find (aqwField[0]);

      if (pHost != NULL  &&  wMethod == kSNEEZE_ABI_METHOD_SEARCH_QUERY)
      {
         char* sText = Packet_Text (aPayload, nSize, 32, aqwField[3]);

         if (sText != NULL)
         {
            Instance_Search_Query (pHost, aqwField[1], (enum eSNEEZE_ABI_SEARCH_STAGE) aqwField[2], sText);
         }

         free (sText);
      }
      else if (pHost != NULL  &&  wMethod == kSNEEZE_ABI_METHOD_SEARCH_CANCEL)
      {
         Instance_Search_Cancel (pHost, aqwField[1]);
      }
      else if (pHost != NULL  &&  wMethod == kSNEEZE_ABI_METHOD_SEARCH_ACTION)
      {
         char* sId   = Packet_Text (aPayload, nSize, 24, aqwField[1]);
         char* sData = (sId != NULL) ? Packet_Text (aPayload, nSize, 24 + aqwField[1], aqwField[2]) : NULL;

         if (sData != NULL)
         {
            Instance_Search_Action (pHost, sId, sData);
         }

         free (sData);
         free (sId);
      }
   }
}

static void Notify_Copresence (uint16_t wMethod, const uint8_t* aPayload, uint64_t nSize)
{
   uint64_t aqwField[3] = { 0, 0, 0 };
   uint64_t nField      = (wMethod == kSNEEZE_ABI_METHOD_COPRESENCE_FOCUS) ? 2 : 3;

   if (nSize >= nField * 8)
   {
      memcpy (aqwField, aPayload, (size_t) nField * 8);

      HOST* pHost = Host_Find (aqwField[0]);

      if (pHost != NULL  &&  wMethod == kSNEEZE_ABI_METHOD_COPRESENCE_FOCUS)
      {
         Instance_Copresence_Focus (pHost, aqwField[1] != 0);
      }
      else if (pHost != NULL  &&  wMethod == kSNEEZE_ABI_METHOD_COPRESENCE_SOUND_RESULT)
      {
         Instance_Copresence_Sound (pHost, aqwField[1], aqwField[2] != 0);
      }
      else if (pHost != NULL  &&  wMethod == kSNEEZE_ABI_METHOD_COPRESENCE_EVENT)
      {
         char* sId   = Packet_Text (aPayload, nSize, 24, aqwField[1]);
         char* sJson = (sId != NULL) ? Packet_Text (aPayload, nSize, 24 + aqwField[1], aqwField[2]) : NULL;

         if (sJson != NULL)
         {
            Instance_Copresence_Event (pHost, sId, sJson);
         }

         free (sJson);
         free (sId);
      }
   }
}

// Decode a host -> guest Notify packet and dispatch to the matching Instance_*
// hook, so a module only ever sees a typed event. Unknown events are inert
// (forward-compatible: a new host event an old module has no hook for is
// silently dropped). An event naming a fabric this module is not currently
// serving is dropped too, so a hook never receives a NULL HOST.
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
#ifdef TEMPORARY_DIGIT_KEYS
      else if (wType == kSNEEZE_ABI_TYPE_VIEWPORT  &&  wMethod == kSNEEZE_ABI_METHOD_VIEWPORT_KEY  &&  nSize >= 8 + 32)
      {
         const uint8_t* aPayload   = aByte + 8;
         uint64_t       twFabricIx = 0;
         uint64_t       nDigit     = 0;

         memcpy (&twFabricIx, aPayload +  0, 8);
         memcpy (&nDigit,     aPayload +  8, 8);

         HOST* pHost = Host_Find (twFabricIx);

         if (pHost != NULL)
         {
            Instance_Key (pHost, (int) nDigit);
         }
      }
#endif
      else if (wType == kSNEEZE_ABI_TYPE_SEARCH)
      {
         Notify_Search (wMethod, aByte + 8, (uint64_t) nSize - 8);
      }
      else if (wType == kSNEEZE_ABI_TYPE_COPRESENCE)
      {
         Notify_Copresence (wMethod, aByte + 8, (uint64_t) nSize - 8);
      }
      else if (wType == kSNEEZE_ABI_TYPE_NETWORK  &&  wMethod == kSNEEZE_ABI_METHOD_NETWORK_REQUEST_COMPLETED  &&  nSize >= 8 + 32)
      {
         const uint8_t* aPayload    = aByte + 8;
         uint64_t       twFabricIx  = 0;
         uint64_t       twRequestIx = 0;
         uint64_t       bSuccess    = 0;

         memcpy (&twFabricIx,  aPayload +  0, 8);
         memcpy (&twRequestIx, aPayload +  8, 8);
         memcpy (&bSuccess,    aPayload + 16, 8);

         HOST* pHost = Host_Find (twFabricIx);

         if (pHost != NULL)
         {
            Instance_Request (pHost, (HREQUEST) twRequestIx, bSuccess != 0);
         }
      }
      else if (wType == kSNEEZE_ABI_TYPE_NETWORK  &&  nSize >= 8 + 32)
      {
         const uint8_t* aPayload   = aByte + 8;
         uint64_t       twFabricIx = 0;
         uint64_t       twSocketIx = 0;
         uint64_t       qwA        = 0;
         uint64_t       qwB        = 0;

         memcpy (&twFabricIx, aPayload +  0, 8);
         memcpy (&twSocketIx, aPayload +  8, 8);
         memcpy (&qwA,        aPayload + 16, 8);
         memcpy (&qwB,        aPayload + 24, 8);

         HOST* pHost = Host_Find (twFabricIx);

         if (pHost != NULL)
         {
            switch (wMethod)
            {
               case kSNEEZE_ABI_METHOD_NETWORK_SOCKET_OPENED:   Instance_Socket_Opened   (pHost, (HSOCKET) twSocketIx); break;
               case kSNEEZE_ABI_METHOD_NETWORK_SOCKET_RECEIVED: Instance_Socket_Received (pHost, (HSOCKET) twSocketIx, qwA != 0, (int64_t) qwB); break;
               case kSNEEZE_ABI_METHOD_NETWORK_SOCKET_FAILED:   Instance_Socket_Failed   (pHost, (HSOCKET) twSocketIx); break;
               case kSNEEZE_ABI_METHOD_NETWORK_SOCKET_CLOSED:   Instance_Socket_Closed   (pHost, (HSOCKET) twSocketIx, (int32_t) qwA, qwB != 0); break;
               case kSNEEZE_ABI_METHOD_NETWORK_IO_OPENED:       Instance_Io_Opened       (pHost, (HIO) twSocketIx); break;
               case kSNEEZE_ABI_METHOD_NETWORK_IO_RECEIVED:     Instance_Io_Received     (pHost, (HIO) twSocketIx, qwA != 0, (int64_t) qwB); break;
               case kSNEEZE_ABI_METHOD_NETWORK_IO_FAILED:       Instance_Io_Failed       (pHost, (HIO) twSocketIx); break;
               case kSNEEZE_ABI_METHOD_NETWORK_IO_CLOSED:       Instance_Io_Closed       (pHost, (HIO) twSocketIx, (int32_t) qwA, qwB != 0); break;
               case kSNEEZE_ABI_METHOD_NETWORK_IO_ACKED:        Instance_Io_Acked        (pHost, (HIO) twSocketIx, qwA, (int64_t) qwB); break;
               default: break;
            }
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
