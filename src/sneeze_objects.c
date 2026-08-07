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

// The typed subsystem surface: CONSOLE, STORAGE, DATA, SERVICES, SCENE, FABRIC, and NODE. Each function packs and sends the matching packet.
// Mirrors sdk/rust/src/objects.rs.

#include <stdlib.h>
#include <string.h>

#include "sneeze.h"
#include "sneeze_ffi.h"

// ---------------------------------------------------------------------------
// CONSOLE - developer console, forwarded to the container's stream.
// ---------------------------------------------------------------------------

static void Console_Message (HOST* pHost, uint16_t wMethod, const char* sText)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_CONSOLE, wMethod);
   Packet_Write_Qword (&Packet, pHost->twFabricIx);
   Packet_Write_Text  (&Packet, sText);

   Packet_Send (&Packet);
}

void Console_Log             (HOST* pHost, const char* sText) { Console_Message (pHost, kSNEEZE_ABI_METHOD_CONSOLE_LOG,             sText); }
void Console_Debug           (HOST* pHost, const char* sText) { Console_Message (pHost, kSNEEZE_ABI_METHOD_CONSOLE_DEBUG,           sText); }
void Console_Info            (HOST* pHost, const char* sText) { Console_Message (pHost, kSNEEZE_ABI_METHOD_CONSOLE_INFO,            sText); }
void Console_Warn            (HOST* pHost, const char* sText) { Console_Message (pHost, kSNEEZE_ABI_METHOD_CONSOLE_WARN,            sText); }
void Console_Error           (HOST* pHost, const char* sText) { Console_Message (pHost, kSNEEZE_ABI_METHOD_CONSOLE_ERROR,           sText); }
void Console_Group           (HOST* pHost, const char* sText) { Console_Message (pHost, kSNEEZE_ABI_METHOD_CONSOLE_GROUP,           sText); }
void Console_Group_Collapsed (HOST* pHost, const char* sText) { Console_Message (pHost, kSNEEZE_ABI_METHOD_CONSOLE_GROUP_COLLAPSED, sText); }
void Console_Count           (HOST* pHost, const char* sText) { Console_Message (pHost, kSNEEZE_ABI_METHOD_CONSOLE_COUNT,           sText); }
void Console_Count_Reset     (HOST* pHost, const char* sText) { Console_Message (pHost, kSNEEZE_ABI_METHOD_CONSOLE_COUNT_RESET,     sText); }
void Console_Time            (HOST* pHost, const char* sText) { Console_Message (pHost, kSNEEZE_ABI_METHOD_CONSOLE_TIME,            sText); }
void Console_Time_End        (HOST* pHost, const char* sText) { Console_Message (pHost, kSNEEZE_ABI_METHOD_CONSOLE_TIME_END,        sText); }
void Console_Time_Log        (HOST* pHost, const char* sText) { Console_Message (pHost, kSNEEZE_ABI_METHOD_CONSOLE_TIME_LOG,        sText); }

void Console_Assert (HOST* pHost, bool bCondition, const char* sText)
{
   SNEEZE_PACKET Packet;

   Packet_New          (&Packet, kSNEEZE_ABI_TYPE_CONSOLE, kSNEEZE_ABI_METHOD_CONSOLE_ASSERT);
   Packet_Write_Qword  (&Packet, pHost->twFabricIx);
   Packet_Write_Number (&Packet, bCondition ? 1 : 0);
   Packet_Write_Text   (&Packet, sText);

   Packet_Send (&Packet);
}

void Console_Group_End (HOST* pHost)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_CONSOLE, kSNEEZE_ABI_METHOD_CONSOLE_GROUP_END);
   Packet_Write_Qword (&Packet, pHost->twFabricIx);

   Packet_Send (&Packet);
}

// Both STORAGE and DATA read a JSON value in one probe and, if the buffer was
// too small, one exact re-read (the host returns the full byte count needed).
// STORAGE and DATA keep their own copies of that dance for structural symmetry
// with the Rust SDK, which duplicates it likewise.

// ---------------------------------------------------------------------------
// STORAGE - persistent JSON document store. An empty path ("") addresses the
// scope's whole root document.
// ---------------------------------------------------------------------------

bool Storage_Has (HOST* pHost, enum eSNEEZE_ABI_SILO_SCOPE eScope, const char* sPath)
{
   SNEEZE_PACKET Packet;

   Packet_New          (&Packet, kSNEEZE_ABI_TYPE_STORAGE, kSNEEZE_ABI_METHOD_STORAGE_HAS);
   Packet_Write_Qword  (&Packet, pHost->twFabricIx);
   Packet_Write_Number (&Packet, (int32_t) eScope);
   Packet_Write_Text   (&Packet, sPath);

   return Packet_Send (&Packet) != 0;
}

bool Storage_Set (HOST* pHost, enum eSNEEZE_ABI_SILO_SCOPE eScope, const char* sPath, const char* sJson)
{
   SNEEZE_PACKET Packet;

   Packet_New          (&Packet, kSNEEZE_ABI_TYPE_STORAGE, kSNEEZE_ABI_METHOD_STORAGE_SET);
   Packet_Write_Qword  (&Packet, pHost->twFabricIx);
   Packet_Write_Number (&Packet, (int32_t) eScope);
   Packet_Write_Text   (&Packet, sPath);
   Packet_Write_Text   (&Packet, sJson);

   return Packet_Send (&Packet) != 0;
}

bool Storage_Remove (HOST* pHost, enum eSNEEZE_ABI_SILO_SCOPE eScope, const char* sPath)
{
   SNEEZE_PACKET Packet;

   Packet_New          (&Packet, kSNEEZE_ABI_TYPE_STORAGE, kSNEEZE_ABI_METHOD_STORAGE_REMOVE);
   Packet_Write_Qword  (&Packet, pHost->twFabricIx);
   Packet_Write_Number (&Packet, (int32_t) eScope);
   Packet_Write_Text   (&Packet, sPath);

   return Packet_Send (&Packet) != 0;
}

static int64_t Storage_Get_Into (HOST* pHost, enum eSNEEZE_ABI_SILO_SCOPE eScope, const char* sPath, uint8_t* aByte, int32_t nSize)
{
   SNEEZE_PACKET Packet;

   Packet_New          (&Packet, kSNEEZE_ABI_TYPE_STORAGE, kSNEEZE_ABI_METHOD_STORAGE_GET);
   Packet_Write_Qword  (&Packet, pHost->twFabricIx);
   Packet_Write_Number (&Packet, (int32_t) eScope);
   Packet_Write_Text   (&Packet, sPath);
   Packet_Write_Bytes  (&Packet, aByte, nSize);

   return Packet_Send (&Packet);
}

char* Storage_Get (HOST* pHost, enum eSNEEZE_ABI_SILO_SCOPE eScope, const char* sPath)
{
   char*    sResult   = NULL;
   int32_t  nCapacity = 256;
   uint8_t* aByte     = (uint8_t*) malloc ((size_t) nCapacity);

   if (aByte != NULL)
   {
      int64_t nProbe = Storage_Get_Into (pHost, eScope, sPath, aByte, nCapacity);

      if (nProbe > 0)
      {
         int64_t nSizeNeeded = nProbe;
         bool    bValid      = true;

         if (nSizeNeeded > (int64_t) nCapacity)
         {
            uint8_t* aLarger = (uint8_t*) realloc (aByte, (size_t) nSizeNeeded);

            if (aLarger != NULL)
            {
               aByte     = aLarger;
               nCapacity = (int32_t) nSizeNeeded;

               int64_t nAgain = Storage_Get_Into (pHost, eScope, sPath, aByte, nCapacity);

               if (nAgain > 0)
               {
                  nSizeNeeded = nAgain;
               }
               else
               {
                  bValid = false;
               }
            }
            else
            {
               bValid = false;
            }
         }

         if (bValid)
         {
            int32_t nCount = (nSizeNeeded < (int64_t) nCapacity) ? (int32_t) nSizeNeeded : nCapacity;
            char*   sText  = (char*) malloc ((size_t) nCount + 1);

            if (sText != NULL)
            {
               memcpy (sText, aByte, (size_t) nCount);
               sText[nCount] = '\0';
               sResult       = sText;
            }
         }
      }

      free (aByte);
   }

   return sResult;
}

// ---------------------------------------------------------------------------
// DATA - the fabric's read-only config "Data" tree (Has and Get only, no scope).
// ---------------------------------------------------------------------------

bool Data_Has (HOST* pHost, const char* sPath)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_DATA, kSNEEZE_ABI_METHOD_DATA_HAS);
   Packet_Write_Qword (&Packet, pHost->twFabricIx);
   Packet_Write_Text  (&Packet, sPath);

   return Packet_Send (&Packet) != 0;
}

static int64_t Data_Get_Into (HOST* pHost, const char* sPath, uint8_t* aByte, int32_t nSize)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_DATA, kSNEEZE_ABI_METHOD_DATA_GET);
   Packet_Write_Qword (&Packet, pHost->twFabricIx);
   Packet_Write_Text  (&Packet, sPath);
   Packet_Write_Bytes (&Packet, aByte, nSize);

   return Packet_Send (&Packet);
}

char* Data_Get (HOST* pHost, const char* sPath)
{
   char*    sResult   = NULL;
   int32_t  nCapacity = 256;
   uint8_t* aByte     = (uint8_t*) malloc ((size_t) nCapacity);

   if (aByte != NULL)
   {
      int64_t nProbe = Data_Get_Into (pHost, sPath, aByte, nCapacity);

      if (nProbe > 0)
      {
         int64_t nSizeNeeded = nProbe;
         bool    bValid      = true;

         if (nSizeNeeded > (int64_t) nCapacity)
         {
            uint8_t* aLarger = (uint8_t*) realloc (aByte, (size_t) nSizeNeeded);

            if (aLarger != NULL)
            {
               aByte     = aLarger;
               nCapacity = (int32_t) nSizeNeeded;

               int64_t nAgain = Data_Get_Into (pHost, sPath, aByte, nCapacity);

               if (nAgain > 0)
               {
                  nSizeNeeded = nAgain;
               }
               else
               {
                  bValid = false;
               }
            }
            else
            {
               bValid = false;
            }
         }

         if (bValid)
         {
            int32_t nCount = (nSizeNeeded < (int64_t) nCapacity) ? (int32_t) nSizeNeeded : nCapacity;
            char*   sText  = (char*) malloc ((size_t) nCount + 1);

            if (sText != NULL)
            {
               memcpy (sText, aByte, (size_t) nCount);
               sText[nCount] = '\0';
               sResult       = sText;
            }
         }
      }

      free (aByte);
   }

   return sResult;
}

// ---------------------------------------------------------------------------
// SERVICES - the fabric's declared services, read-only and on-demand, keyed by
// service name (the DATA dance, one level by name). Get returns the named
// service's whole JSON object as text (malloc'd, caller frees) for the module
// to parse itself.
// ---------------------------------------------------------------------------

bool Services_Has (HOST* pHost, const char* sName)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_SERVICES, kSNEEZE_ABI_METHOD_SERVICES_HAS);
   Packet_Write_Qword (&Packet, pHost->twFabricIx);
   Packet_Write_Text  (&Packet, sName);

   return Packet_Send (&Packet) != 0;
}

static int64_t Services_Get_Into (HOST* pHost, const char* sName, uint8_t* aByte, int32_t nSize)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_SERVICES, kSNEEZE_ABI_METHOD_SERVICES_GET);
   Packet_Write_Qword (&Packet, pHost->twFabricIx);
   Packet_Write_Text  (&Packet, sName);
   Packet_Write_Bytes (&Packet, aByte, nSize);

   return Packet_Send (&Packet);
}

char* Services_Get (HOST* pHost, const char* sName)
{
   char*    sResult   = NULL;
   int32_t  nCapacity = 256;
   uint8_t* aByte     = (uint8_t*) malloc ((size_t) nCapacity);

   if (aByte != NULL)
   {
      int64_t nProbe = Services_Get_Into (pHost, sName, aByte, nCapacity);

      if (nProbe > 0)
      {
         int64_t nSizeNeeded = nProbe;
         bool    bValid      = true;

         if (nSizeNeeded > (int64_t) nCapacity)
         {
            uint8_t* aLarger = (uint8_t*) realloc (aByte, (size_t) nSizeNeeded);

            if (aLarger != NULL)
            {
               aByte     = aLarger;
               nCapacity = (int32_t) nSizeNeeded;

               int64_t nAgain = Services_Get_Into (pHost, sName, aByte, nCapacity);

               if (nAgain > 0)
               {
                  nSizeNeeded = nAgain;
               }
               else
               {
                  bValid = false;
               }
            }
            else
            {
               bValid = false;
            }
         }

         if (bValid)
         {
            int32_t nCount = (nSizeNeeded < (int64_t) nCapacity) ? (int32_t) nSizeNeeded : nCapacity;
            char*   sText  = (char*) malloc ((size_t) nCount + 1);

            if (sText != NULL)
            {
               memcpy (sText, aByte, (size_t) nCount);
               sText[nCount] = '\0';
               sResult       = sText;
            }
         }
      }

      free (aByte);
   }

   return sResult;
}

// ---------------------------------------------------------------------------
// FABRIC - node-tree construction on the fabric's container. The first two hand
// the fabric to a browser-assigned map service; the rest are the guest-assigned
// node-tree calls. Method order matches sneeze_abi.h.
// ---------------------------------------------------------------------------

// Connect a map service. Fabric_Node_Map_Service takes a caller-filled struct;
// the _Ex form names a service the host reads from the fabric's Services[name]
// and fills the struct itself. Both hand the host a SNEEZE_ABI_MAP_SERVICE.
bool Fabric_Node_Map_Service (HOST* pHost, const SNEEZE_MAP_SERVICE* pService)
{
   bool bResult = false;

   if (pService != NULL)
   {
      SNEEZE_PACKET Packet;

      Packet_New         (&Packet, kSNEEZE_ABI_TYPE_FABRIC, kSNEEZE_ABI_METHOD_FABRIC_NODE_MAP_SERVICE);
      Packet_Write_Qword (&Packet, pHost->twFabricIx);
      Packet_Write_Bytes (&Packet, pService, SNEEZE_ABI_MAP_SERVICE_SIZE);

      bResult = Packet_Send (&Packet) != 0;
   }

   return bResult;
}

bool Fabric_Node_Map_Service_Ex (HOST* pHost, const char* sName)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_FABRIC, kSNEEZE_ABI_METHOD_FABRIC_NODE_MAP_SERVICE_EX);
   Packet_Write_Qword (&Packet, pHost->twFabricIx);
   Packet_Write_Text  (&Packet, sName);

   return Packet_Send (&Packet) != 0;
}

HNODE Fabric_Node_Map_Data (HOST* pHost, const char* sPath)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_FABRIC, kSNEEZE_ABI_METHOD_FABRIC_NODE_MAP_DATA);
   Packet_Write_Qword (&Packet, pHost->twFabricIx);
   Packet_Write_Text  (&Packet, sPath);

   return (HNODE) Packet_Send (&Packet);
}

HNODE Fabric_Node_Root (HOST* pHost, HMAPOBJECT pObject)
{
   HNODE qwResult = (HNODE) SNEEZE_OBJECTIX_ERROR;

   if (pObject != 0)
   {
      SNEEZE_PACKET Packet;
      const void*   pByte = (const void*) (uintptr_t) pObject;

      Packet_New         (&Packet, kSNEEZE_ABI_TYPE_FABRIC, kSNEEZE_ABI_METHOD_FABRIC_NODE_ROOT);
      Packet_Write_Qword (&Packet, pHost->twFabricIx);
      Packet_Write_Bytes (&Packet, pByte, SNEEZE_ABI_MAPOBJECT_SIZE);

      qwResult = (HNODE) Packet_Send (&Packet);
   }

   return qwResult;
}

HNODE Fabric_Node_Open (HOST* pHost, HMAPOBJECT pObject)
{
   HNODE qwResult = (HNODE) SNEEZE_OBJECTIX_ERROR;

   (void) pHost;

   if (pObject != 0)
   {
      SNEEZE_PACKET Packet;
      const void*   pByte = (const void*) (uintptr_t) pObject;

      Packet_New         (&Packet, kSNEEZE_ABI_TYPE_FABRIC, kSNEEZE_ABI_METHOD_FABRIC_NODE_OPEN);
      Packet_Write_Bytes (&Packet, pByte, SNEEZE_ABI_MAPOBJECT_SIZE);

      qwResult = (HNODE) Packet_Send (&Packet);
   }

   return qwResult;
}

// Node close takes only the node; pHost is accepted only for symmetry.
bool Fabric_Node_Close (HOST* pHost, HNODE qwComposed)
{
   SNEEZE_PACKET Packet;

   (void) pHost;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_FABRIC, kSNEEZE_ABI_METHOD_FABRIC_NODE_CLOSE);
   Packet_Write_Qword (&Packet, qwComposed);

   return Packet_Send (&Packet) != 0;
}

// ---------------------------------------------------------------------------
// NODE - a live scene object, mutated by its composed index.
// ---------------------------------------------------------------------------

void Node_Position (HNODE qwComposed, double dX, double dY, double dZ)
{
   SNEEZE_PACKET Packet;

   Packet_New          (&Packet, kSNEEZE_ABI_TYPE_NODE, kSNEEZE_ABI_METHOD_NODE_POSITION);
   Packet_Write_Qword  (&Packet, qwComposed);
   Packet_Write_Double (&Packet, dX);
   Packet_Write_Double (&Packet, dY);
   Packet_Write_Double (&Packet, dZ);

   Packet_Send (&Packet);
}

void Node_Rotation (HNODE qwComposed, double dX, double dY, double dZ, double dW)
{
   SNEEZE_PACKET Packet;

   Packet_New          (&Packet, kSNEEZE_ABI_TYPE_NODE, kSNEEZE_ABI_METHOD_NODE_ROTATION);
   Packet_Write_Qword  (&Packet, qwComposed);
   Packet_Write_Double (&Packet, dX);
   Packet_Write_Double (&Packet, dY);
   Packet_Write_Double (&Packet, dZ);
   Packet_Write_Double (&Packet, dW);

   Packet_Send (&Packet);
}

void Node_Scale (HNODE qwComposed, double dScale)
{
   SNEEZE_PACKET Packet;

   Packet_New          (&Packet, kSNEEZE_ABI_TYPE_NODE, kSNEEZE_ABI_METHOD_NODE_SCALE);
   Packet_Write_Qword  (&Packet, qwComposed);
   Packet_Write_Double (&Packet, dScale);

   Packet_Send (&Packet);
}

void Node_Scale_Axes (HNODE qwComposed, double dX, double dY, double dZ)
{
   SNEEZE_PACKET Packet;

   Packet_New          (&Packet, kSNEEZE_ABI_TYPE_NODE, kSNEEZE_ABI_METHOD_NODE_SCALE_AXES);
   Packet_Write_Qword  (&Packet, qwComposed);
   Packet_Write_Double (&Packet, dX);
   Packet_Write_Double (&Packet, dY);
   Packet_Write_Double (&Packet, dZ);

   Packet_Send (&Packet);
}

void Node_Bound (HNODE qwComposed, double dX, double dY, double dZ)
{
   SNEEZE_PACKET Packet;

   Packet_New          (&Packet, kSNEEZE_ABI_TYPE_NODE, kSNEEZE_ABI_METHOD_NODE_BOUND);
   Packet_Write_Qword  (&Packet, qwComposed);
   Packet_Write_Double (&Packet, dX);
   Packet_Write_Double (&Packet, dY);
   Packet_Write_Double (&Packet, dZ);

   Packet_Send (&Packet);
}

void Node_Name (HNODE qwComposed, const char* sName)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_NODE, kSNEEZE_ABI_METHOD_NODE_NAME);
   Packet_Write_Qword (&Packet, qwComposed);
   Packet_Write_Text  (&Packet, sName);

   Packet_Send (&Packet);
}

void Node_Resource (HNODE qwComposed, const char* sUrl)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_NODE, kSNEEZE_ABI_METHOD_NODE_RESOURCE);
   Packet_Write_Qword (&Packet, qwComposed);
   Packet_Write_Text  (&Packet, sUrl);

   Packet_Send (&Packet);
}

void Node_Panel (HNODE qwComposed, const char* sRml)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_NODE, kSNEEZE_ABI_METHOD_NODE_PANEL);
   Packet_Write_Qword (&Packet, qwComposed);
   Packet_Write_Text  (&Packet, sRml);

   Packet_Send (&Packet);
}

uint16_t Node_Class    (HNODE qwComposed) { return SNEEZE_OBJECTIX_CLASS (qwComposed); }
uint64_t Node_ObjectIx (HNODE qwComposed) { return SNEEZE_OBJECTIX_INDEX (qwComposed); }
bool     Node_IsValid  (HNODE qwComposed) { return (qwComposed != SNEEZE_OBJECTIX_ERROR)  &&  (qwComposed != 0); }

// ---------------------------------------------------------------------------
// CHRONO - the wall clock. Bare scalars (Time/Date) skip the struct; Now fills
// a fresh MOMENT. The civil breakdown / formatting / parsing of a MOMENT lives
// in sneeze_moment.c (fabric-agnostic); only the wall-clock reads here carry the
// fabric.
// ---------------------------------------------------------------------------

int64_t Chrono_Time (HOST* pHost)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_CHRONO, kSNEEZE_ABI_METHOD_CHRONO_TIME);
   Packet_Write_Qword (&Packet, pHost->twFabricIx);

   return Packet_Send (&Packet);
}

int64_t Chrono_Date (HOST* pHost)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_CHRONO, kSNEEZE_ABI_METHOD_CHRONO_DATE);
   Packet_Write_Qword (&Packet, pHost->twFabricIx);

   return Packet_Send (&Packet);
}

SNEEZE_MOMENT Chrono_Now (HOST* pHost)
{
   SNEEZE_MOMENT Moment = Moment_Null ();
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_CHRONO, kSNEEZE_ABI_METHOD_CHRONO_NOW);
   Packet_Write_Qword (&Packet, pHost->twFabricIx);
   Packet_Write_Bytes (&Packet, &Moment, SNEEZE_ABI_MOMENT_SIZE);

   Packet_Send (&Packet);

   return Moment;
}

// ---------------------------------------------------------------------------
// PERFORMANCE - the monotonic high-resolution clock, with a per-fabric origin.
// ---------------------------------------------------------------------------

int64_t Performance_Now (HOST* pHost)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_PERFORMANCE, kSNEEZE_ABI_METHOD_PERFORMANCE_NOW);
   Packet_Write_Qword (&Packet, pHost->twFabricIx);

   return Packet_Send (&Packet);
}

SNEEZE_MOMENT Performance_Origin (HOST* pHost)
{
   SNEEZE_MOMENT Moment = Moment_Null ();
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_PERFORMANCE, kSNEEZE_ABI_METHOD_PERFORMANCE_ORIGIN);
   Packet_Write_Qword (&Packet, pHost->twFabricIx);
   Packet_Write_Bytes (&Packet, &Moment, SNEEZE_ABI_MOMENT_SIZE);

   Packet_Send (&Packet);

   return Moment;
}

// ---------------------------------------------------------------------------
// TIMER - one-shot (Set) and repeating (Interval) callbacks. Both arm via
// TIMER_SET with a bRepeat flag and return a twTimerIx (0 = failure).
// ---------------------------------------------------------------------------

static uint64_t Timer_Arm (HOST* pHost, int32_t nValue, enum eSNEEZE_ABI_TIMER_UNIT eUnit, uint64_t qwParam, bool bRepeat)
{
   SNEEZE_PACKET Packet;

   Packet_New          (&Packet, kSNEEZE_ABI_TYPE_TIMER, kSNEEZE_ABI_METHOD_TIMER_SET);
   Packet_Write_Qword  (&Packet, pHost->twFabricIx);
   Packet_Write_Number (&Packet, (int32_t) eUnit);
   Packet_Write_Number (&Packet, nValue);
   Packet_Write_Qword  (&Packet, qwParam);
   Packet_Write_Number (&Packet, bRepeat ? 1 : 0);

   return (uint64_t) Packet_Send (&Packet);
}

uint64_t Timer_Set (HOST* pHost, int32_t nValue, enum eSNEEZE_ABI_TIMER_UNIT eUnit, uint64_t qwParam)
{
   return Timer_Arm (pHost, nValue, eUnit, qwParam, false);
}

uint64_t Timer_Interval (HOST* pHost, int32_t nValue, enum eSNEEZE_ABI_TIMER_UNIT eUnit, uint64_t qwParam)
{
   return Timer_Arm (pHost, nValue, eUnit, qwParam, true);
}

bool Timer_Clear (HOST* pHost, uint64_t twTimerIx)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_TIMER, kSNEEZE_ABI_METHOD_TIMER_CLEAR);
   Packet_Write_Qword (&Packet, pHost->twFabricIx);
   Packet_Write_Qword (&Packet, twTimerIx);

   return Packet_Send (&Packet) != 0;
}
