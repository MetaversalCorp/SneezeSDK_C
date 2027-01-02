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

// The typed subsystem surface: CONSOLE, STORAGE, DATA, SERVICES, SCENE, FABRIC, NODE, NETWORK, and REQUEST. Each function packs and sends the matching packet.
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

static int64_t Storage_Value_Into (HOST* pHost, enum eSNEEZE_ABI_SILO_SCOPE eScope, const char* sPath, uint8_t* aByte, int32_t nSize)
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
      int64_t nProbe = Storage_Value_Into (pHost, eScope, sPath, aByte, nCapacity);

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

               int64_t nAgain = Storage_Value_Into (pHost, eScope, sPath, aByte, nCapacity);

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

static int64_t Data_Value_Into (HOST* pHost, const char* sPath, uint8_t* aByte, int32_t nSize)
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
      int64_t nProbe = Data_Value_Into (pHost, sPath, aByte, nCapacity);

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

               int64_t nAgain = Data_Value_Into (pHost, sPath, aByte, nCapacity);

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

static int64_t Services_Value_Into (HOST* pHost, const char* sName, uint8_t* aByte, int32_t nSize)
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
      int64_t nProbe = Services_Value_Into (pHost, sName, aByte, nCapacity);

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

               int64_t nAgain = Services_Value_Into (pHost, sName, aByte, nCapacity);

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

void Node_Position_Set (HNODE qwComposed, double dX, double dY, double dZ)
{
   SNEEZE_PACKET Packet;

   Packet_New          (&Packet, kSNEEZE_ABI_TYPE_NODE, kSNEEZE_ABI_METHOD_NODE_POSITION);
   Packet_Write_Qword  (&Packet, qwComposed);
   Packet_Write_Double (&Packet, dX);
   Packet_Write_Double (&Packet, dY);
   Packet_Write_Double (&Packet, dZ);

   Packet_Send (&Packet);
}

void Node_Rotation_Set (HNODE qwComposed, double dX, double dY, double dZ, double dW)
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

void Node_Scale_Set (HNODE qwComposed, double dScale)
{
   SNEEZE_PACKET Packet;

   Packet_New          (&Packet, kSNEEZE_ABI_TYPE_NODE, kSNEEZE_ABI_METHOD_NODE_SCALE);
   Packet_Write_Qword  (&Packet, qwComposed);
   Packet_Write_Double (&Packet, dScale);

   Packet_Send (&Packet);
}

void Node_Scale_Axes_Set (HNODE qwComposed, double dX, double dY, double dZ)
{
   SNEEZE_PACKET Packet;

   Packet_New          (&Packet, kSNEEZE_ABI_TYPE_NODE, kSNEEZE_ABI_METHOD_NODE_SCALE_AXES);
   Packet_Write_Qword  (&Packet, qwComposed);
   Packet_Write_Double (&Packet, dX);
   Packet_Write_Double (&Packet, dY);
   Packet_Write_Double (&Packet, dZ);

   Packet_Send (&Packet);
}

void Node_Bound_Set (HNODE qwComposed, double dX, double dY, double dZ)
{
   SNEEZE_PACKET Packet;

   Packet_New          (&Packet, kSNEEZE_ABI_TYPE_NODE, kSNEEZE_ABI_METHOD_NODE_BOUND);
   Packet_Write_Qword  (&Packet, qwComposed);
   Packet_Write_Double (&Packet, dX);
   Packet_Write_Double (&Packet, dY);
   Packet_Write_Double (&Packet, dZ);

   Packet_Send (&Packet);
}

void Node_Name_Set (HNODE qwComposed, const char* sName)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_NODE, kSNEEZE_ABI_METHOD_NODE_NAME);
   Packet_Write_Qword (&Packet, qwComposed);
   Packet_Write_Text  (&Packet, sName);

   Packet_Send (&Packet);
}

void Node_Resource_Set (HNODE qwComposed, const char* sUrl)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_NODE, kSNEEZE_ABI_METHOD_NODE_RESOURCE);
   Packet_Write_Qword (&Packet, qwComposed);
   Packet_Write_Text  (&Packet, sUrl);

   Packet_Send (&Packet);
}

void Node_Panel_Set (HNODE qwComposed, const char* sRml)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_NODE, kSNEEZE_ABI_METHOD_NODE_PANEL);
   Packet_Write_Qword (&Packet, qwComposed);
   Packet_Write_Text  (&Packet, sRml);

   Packet_Send (&Packet);
}

static bool Node_Doubles (HNODE qwComposed, uint16_t wMethod, double* pValue, int32_t nCount)
{
   bool bResult = false;

   if (pValue != NULL  &&  nCount > 0)
   {
      SNEEZE_PACKET Packet;

      Packet_New         (&Packet, kSNEEZE_ABI_TYPE_NODE, wMethod);
      Packet_Write_Qword (&Packet, qwComposed);
      Packet_Write_Bytes (&Packet, pValue, nCount * (int32_t) sizeof (double));

      bResult = Packet_Send (&Packet) == (int64_t) nCount * (int64_t) sizeof (double);
   }

   return bResult;
}

static int64_t Node_Text_Into (HNODE qwComposed, uint16_t wMethod, uint8_t* aByte, int32_t nSize)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_NODE, wMethod);
   Packet_Write_Qword (&Packet, qwComposed);
   Packet_Write_Bytes (&Packet, aByte, nSize);

   return Packet_Send (&Packet);
}

static char* Node_Text (HNODE qwComposed, uint16_t wMethod)
{
   char*    sResult   = NULL;
   int32_t  nCapacity = 256;
   uint8_t* aByte     = (uint8_t*) malloc ((size_t) nCapacity);

   if (aByte != NULL)
   {
      int64_t nProbe = Node_Text_Into (qwComposed, wMethod, aByte, nCapacity);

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

               int64_t nAgain = Node_Text_Into (qwComposed, wMethod, aByte, nCapacity);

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

bool Node_Position (HNODE qwComposed, double* pX, double* pY, double* pZ)
{
   double aValue[3] = { 0.0, 0.0, 0.0 };
   bool   bResult   = Node_Doubles (qwComposed, kSNEEZE_ABI_METHOD_NODE_POSITION_GET, aValue, 3);

   if (bResult)
   {
      if (pX) *pX = aValue[0];
      if (pY) *pY = aValue[1];
      if (pZ) *pZ = aValue[2];
   }

   return bResult;
}

bool Node_Rotation (HNODE qwComposed, double* pX, double* pY, double* pZ, double* pW)
{
   double aValue[4] = { 0.0, 0.0, 0.0, 1.0 };
   bool   bResult   = Node_Doubles (qwComposed, kSNEEZE_ABI_METHOD_NODE_ROTATION_GET, aValue, 4);

   if (bResult)
   {
      if (pX) *pX = aValue[0];
      if (pY) *pY = aValue[1];
      if (pZ) *pZ = aValue[2];
      if (pW) *pW = aValue[3];
   }

   return bResult;
}

bool Node_Scale (HNODE qwComposed, double* pScale)
{
   double dScale  = 0.0;
   bool   bResult = Node_Doubles (qwComposed, kSNEEZE_ABI_METHOD_NODE_SCALE_GET, &dScale, 1);

   if (bResult  &&  pScale)
      *pScale = dScale;

   return bResult;
}

bool Node_Scale_Axes (HNODE qwComposed, double* pX, double* pY, double* pZ)
{
   double aValue[3] = { 0.0, 0.0, 0.0 };
   bool   bResult   = Node_Doubles (qwComposed, kSNEEZE_ABI_METHOD_NODE_SCALE_AXES_GET, aValue, 3);

   if (bResult)
   {
      if (pX) *pX = aValue[0];
      if (pY) *pY = aValue[1];
      if (pZ) *pZ = aValue[2];
   }

   return bResult;
}

bool Node_Bound (HNODE qwComposed, double* pX, double* pY, double* pZ)
{
   double aValue[3] = { 0.0, 0.0, 0.0 };
   bool   bResult   = Node_Doubles (qwComposed, kSNEEZE_ABI_METHOD_NODE_BOUND_GET, aValue, 3);

   if (bResult)
   {
      if (pX) *pX = aValue[0];
      if (pY) *pY = aValue[1];
      if (pZ) *pZ = aValue[2];
   }

   return bResult;
}

char* Node_Name (HNODE qwComposed)
{
   return Node_Text (qwComposed, kSNEEZE_ABI_METHOD_NODE_NAME_GET);
}

char* Node_Resource (HNODE qwComposed)
{
   return Node_Text (qwComposed, kSNEEZE_ABI_METHOD_NODE_RESOURCE_GET);
}

char* Node_Panel (HNODE qwComposed)
{
   return Node_Text (qwComposed, kSNEEZE_ABI_METHOD_NODE_PANEL_GET);
}

uint16_t Node_Class    (HNODE qwComposed) { return SNEEZE_OBJECTIX_CLASS (qwComposed); }
uint64_t Node_ObjectIx (HNODE qwComposed) { return SNEEZE_OBJECTIX_INDEX (qwComposed); }
bool     Node_IsValid  (HNODE qwComposed) { return (qwComposed != SNEEZE_OBJECTIX_ERROR)  &&  (qwComposed != 0); }

// ---------------------------------------------------------------------------
// CHRONO - the clock, read on any of the four scales. The scalar reads skip the
// struct; Now fills a fresh MOMENT. The breakdown / formatting / parsing of a
// MOMENT lives in sneeze_moment.c (fabric-agnostic); only the clock reads here
// carry the fabric.
// ---------------------------------------------------------------------------

static int64_t Chrono_Scale (HOST* pHost, uint16_t wMethod)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_CHRONO, wMethod);
   Packet_Write_Qword (&Packet, pHost->twFabricIx);

   return Packet_Send (&Packet);
}

int64_t Chrono_Ut (HOST* pHost) { return Chrono_Scale (pHost, kSNEEZE_ABI_METHOD_CHRONO_UT); }
int64_t Chrono_Wt (HOST* pHost) { return Chrono_Scale (pHost, kSNEEZE_ABI_METHOD_CHRONO_WT); }
int64_t Chrono_Tt (HOST* pHost) { return Chrono_Scale (pHost, kSNEEZE_ABI_METHOD_CHRONO_TT); }
int64_t Chrono_Mt (HOST* pHost) { return Chrono_Scale (pHost, kSNEEZE_ABI_METHOD_CHRONO_MT); }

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

// ---------------------------------------------------------------------------
// SEARCH - the fabric's answers to the browser's search box.
// ---------------------------------------------------------------------------

bool Search_Register (HOST* pHost, const char* sPlaceholder)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_SEARCH, kSNEEZE_ABI_METHOD_SEARCH_REGISTER);
   Packet_Write_Qword (&Packet, pHost->twFabricIx);
   Packet_Write_Text  (&Packet, (sPlaceholder != NULL) ? sPlaceholder : "");

   return Packet_Send (&Packet) != 0;
}

bool Search_Unregister (HOST* pHost)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_SEARCH, kSNEEZE_ABI_METHOD_SEARCH_UNREGISTER);
   Packet_Write_Qword (&Packet, pHost->twFabricIx);

   return Packet_Send (&Packet) != 0;
}

bool Search_Result (HOST* pHost, uint64_t twQueryIx, const char* sJson)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_SEARCH, kSNEEZE_ABI_METHOD_SEARCH_RESULT);
   Packet_Write_Qword (&Packet, pHost->twFabricIx);
   Packet_Write_Qword (&Packet, twQueryIx);
   Packet_Write_Text  (&Packet, (sJson != NULL) ? sJson : "");

   return Packet_Send (&Packet) != 0;
}

bool Search_Done (HOST* pHost, uint64_t twQueryIx)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_SEARCH, kSNEEZE_ABI_METHOD_SEARCH_DONE);
   Packet_Write_Qword (&Packet, pHost->twFabricIx);
   Packet_Write_Qword (&Packet, twQueryIx);

   return Packet_Send (&Packet) != 0;
}

// ---------------------------------------------------------------------------
// COPRESENCE - the fabric's part of the browser's quick menu.
// ---------------------------------------------------------------------------

static int64_t Copresence_Send (HOST* pHost, uint16_t wMethod, const char* sJson)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_COPRESENCE, wMethod);
   Packet_Write_Qword (&Packet, pHost->twFabricIx);
   Packet_Write_Text  (&Packet, (sJson != NULL) ? sJson : "");

   return Packet_Send (&Packet);
}

bool Copresence_Register (HOST* pHost, const char* sJson)
{
   return Copresence_Send (pHost, kSNEEZE_ABI_METHOD_COPRESENCE_REGISTER, sJson) != 0;
}

bool Copresence_Unregister (HOST* pHost)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_COPRESENCE, kSNEEZE_ABI_METHOD_COPRESENCE_UNREGISTER);
   Packet_Write_Qword (&Packet, pHost->twFabricIx);

   return Packet_Send (&Packet) != 0;
}

bool Copresence_Value (HOST* pHost, const char* sJson)
{
   return Copresence_Send (pHost, kSNEEZE_ABI_METHOD_COPRESENCE_VALUE, sJson) != 0;
}

uint64_t Copresence_Sound (HOST* pHost, const char* sJson)
{
   return (uint64_t) Copresence_Send (pHost, kSNEEZE_ABI_METHOD_COPRESENCE_SOUND, sJson);
}

// ---------------------------------------------------------------------------
// NETWORK - the fabric's window onto the network. Open hands back an HREQUEST
// (0 = refused); the URL is resolved host-side against the fabric's own URL.
// ---------------------------------------------------------------------------

HREQUEST Network_Request_Open (HOST* pHost, enum eSNEEZE_ABI_REQUEST_VERB eVerb, const char* sUrl)
{
   return Network_Request_Open_Ex (pHost, eVerb, sUrl, "");
}

HREQUEST Network_Request_Open_Ex (HOST* pHost, enum eSNEEZE_ABI_REQUEST_VERB eVerb, const char* sUrl, const char* sIntegrity)
{
   SNEEZE_PACKET Packet;

   Packet_New          (&Packet, kSNEEZE_ABI_TYPE_NETWORK, kSNEEZE_ABI_METHOD_NETWORK_REQUEST_OPEN);
   Packet_Write_Qword  (&Packet, pHost->twFabricIx);
   Packet_Write_Number (&Packet, (int32_t) eVerb);
   Packet_Write_Text   (&Packet, sUrl);
   Packet_Write_Text   (&Packet, sIntegrity);

   return (HREQUEST) Packet_Send (&Packet);
}

// ---------------------------------------------------------------------------
// REQUEST - one HTTP exchange. Every method past the open is addressed by the
// request handle alone, so the packets are uniform: the handle, then whatever
// that method needs.
// ---------------------------------------------------------------------------

// The shape shared by every handle-only scalar read (state/status/size/cached).
static int64_t Request_Scalar (HREQUEST pRequest, uint16_t wMethod)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_NETWORK, wMethod);
   Packet_Write_Qword (&Packet, pRequest);

   return Packet_Send (&Packet);
}

// One out-buffer read. sName carries the header name for HEADER_GET and is NULL
// for every other read, which takes no argument beyond the handle.
static int64_t Request_Value_Into (HREQUEST pRequest, uint16_t wMethod, const char* sName, uint8_t* aByte, int32_t nSize)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_NETWORK, wMethod);
   Packet_Write_Qword (&Packet, pRequest);

   if (sName != NULL)
   {
      Packet_Write_Text (&Packet, sName);
   }

   Packet_Write_Bytes (&Packet, aByte, nSize);

   return Packet_Send (&Packet);
}

// The Storage_Get dance: one probe into a small buffer, then one exact re-read if
// the value did not fit. Every string read this way is header-sized, so the probe
// almost always wins. Returns a malloc'd, NUL-terminated string, or NULL.
static char* Request_Value_Get (HREQUEST pRequest, uint16_t wMethod, const char* sName)
{
   char*    sResult   = NULL;
   int32_t  nCapacity = 256;
   uint8_t* aByte     = (uint8_t*) malloc ((size_t) nCapacity);

   if (aByte != NULL)
   {
      int64_t nProbe = Request_Value_Into (pRequest, wMethod, sName, aByte, nCapacity);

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

               int64_t nAgain = Request_Value_Into (pRequest, wMethod, sName, aByte, nCapacity);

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

bool Request_Header_Set (HREQUEST pRequest, const char* sName, const char* sValue)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_NETWORK, kSNEEZE_ABI_METHOD_NETWORK_REQUEST_HEADER_SET);
   Packet_Write_Qword (&Packet, pRequest);
   Packet_Write_Text  (&Packet, sName);
   Packet_Write_Text  (&Packet, sValue);

   return Packet_Send (&Packet) != 0;
}

bool Request_Timeout_Set (HREQUEST pRequest, int32_t nMilli)
{
   SNEEZE_PACKET Packet;

   Packet_New          (&Packet, kSNEEZE_ABI_TYPE_NETWORK, kSNEEZE_ABI_METHOD_NETWORK_REQUEST_TIMEOUT_SET);
   Packet_Write_Qword  (&Packet, pRequest);
   Packet_Write_Number (&Packet, nMilli);

   return Packet_Send (&Packet) != 0;
}

static bool Request_Issue (HREQUEST pRequest, const uint8_t* aByte, int32_t nSize)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_NETWORK, kSNEEZE_ABI_METHOD_NETWORK_REQUEST_SEND);
   Packet_Write_Qword (&Packet, pRequest);
   Packet_Write_Bytes (&Packet, aByte, nSize);

   return Packet_Send (&Packet) != 0;
}

bool Request_Send (HREQUEST pRequest)
{
   return Request_Issue (pRequest, NULL, 0);
}

bool Request_Send_Text (HREQUEST pRequest, const char* sText)
{
   return Request_Issue (pRequest, (const uint8_t*) sText, (sText != NULL) ? (int32_t) strlen (sText) : 0);
}

bool Request_Send_Bytes (HREQUEST pRequest, const uint8_t* aByte, int32_t nSize)
{
   return Request_Issue (pRequest, aByte, nSize);
}

bool Request_Abort (HREQUEST pRequest)
{
   return Request_Scalar (pRequest, kSNEEZE_ABI_METHOD_NETWORK_REQUEST_ABORT) != 0;
}

bool Request_Close (HREQUEST pRequest)
{
   return Request_Scalar (pRequest, kSNEEZE_ABI_METHOD_NETWORK_REQUEST_CLOSE) != 0;
}

enum eSNEEZE_ABI_REQUEST_STATE Request_State (HREQUEST pRequest)
{
   return (enum eSNEEZE_ABI_REQUEST_STATE) Request_Scalar (pRequest, kSNEEZE_ABI_METHOD_NETWORK_REQUEST_STATE);
}

int32_t Request_Status   (HREQUEST pRequest) { return (int32_t) Request_Scalar (pRequest, kSNEEZE_ABI_METHOD_NETWORK_REQUEST_STATUS); }
int64_t Request_Size     (HREQUEST pRequest) { return           Request_Scalar (pRequest, kSNEEZE_ABI_METHOD_NETWORK_REQUEST_SIZE); }
bool    Request_IsCached (HREQUEST pRequest) { return           Request_Scalar (pRequest, kSNEEZE_ABI_METHOD_NETWORK_REQUEST_IS_CACHED) != 0; }
bool    Request_IsValid  (HREQUEST pRequest) { return pRequest != 0; }

char* Request_Status_Text  (HREQUEST pRequest) { return Request_Value_Get (pRequest, kSNEEZE_ABI_METHOD_NETWORK_REQUEST_STATUS_TEXT,  NULL); }
char* Request_Url          (HREQUEST pRequest) { return Request_Value_Get (pRequest, kSNEEZE_ABI_METHOD_NETWORK_REQUEST_URL,          NULL); }
char* Request_Header_All   (HREQUEST pRequest) { return Request_Value_Get (pRequest, kSNEEZE_ABI_METHOD_NETWORK_REQUEST_HEADER_ALL,   NULL); }
char* Request_Content_Type (HREQUEST pRequest) { return Request_Value_Get (pRequest, kSNEEZE_ABI_METHOD_NETWORK_REQUEST_CONTENT_TYPE, NULL); }
char* Request_Error        (HREQUEST pRequest) { return Request_Value_Get (pRequest, kSNEEZE_ABI_METHOD_NETWORK_REQUEST_ERROR,        NULL); }

char* Request_Header (HREQUEST pRequest, const char* sName)
{
   return Request_Value_Get (pRequest, kSNEEZE_ABI_METHOD_NETWORK_REQUEST_HEADER_GET, sName);
}

// Bodies are the one read that can be megabytes, so this asks for the size first
// (a zero-length buffer is a size query the host answers without writing) and
// then reads it exactly, rather than probing into a small buffer the way the
// header-sized strings above do.
uint8_t* Request_Body (HREQUEST pRequest, int32_t* pnSize)
{
   uint8_t* aResult = NULL;
   int32_t  nSize   = 0;
   int64_t  nNeeded = Request_Value_Into (pRequest, kSNEEZE_ABI_METHOD_NETWORK_REQUEST_BODY, NULL, NULL, 0);

   if (nNeeded > 0)
   {
      uint8_t* aByte = (uint8_t*) malloc ((size_t) nNeeded);

      if (aByte != NULL)
      {
         int64_t nRead = Request_Value_Into (pRequest, kSNEEZE_ABI_METHOD_NETWORK_REQUEST_BODY, NULL, aByte, (int32_t) nNeeded);

         // The body cannot grow between the two calls (the host snapshots it on
         // completion), so a short read means the handle went away underneath us.
         if (nRead > 0)
         {
            aResult = aByte;
            nSize   = (nRead < nNeeded) ? (int32_t) nRead : (int32_t) nNeeded;
         }
         else
         {
            free (aByte);
         }
      }
   }

   if (pnSize != NULL)
   {
      *pnSize = nSize;
   }

   return aResult;
}

char* Request_Text (HREQUEST pRequest)
{
   char*    sResult = NULL;
   int32_t  nSize   = 0;
   uint8_t* aBody   = Request_Body (pRequest, &nSize);

   if (aBody != NULL)
   {
      char* sText = (char*) malloc ((size_t) nSize + 1);

      if (sText != NULL)
      {
         memcpy (sText, aBody, (size_t) nSize);
         sText[nSize] = '\0';
         sResult      = sText;
      }

      free (aBody);
   }

   return sResult;
}

// ---------------------------------------------------------------------------
// SOCKET - one WebSocket connection. Open hands back an HSOCKET (0 = refused);
// unlike a request URL, a socket URL is not resolved, so it must be absolute.
// ---------------------------------------------------------------------------

HSOCKET Network_Socket_Open (HOST* pHost, const char* sUrl)
{
   return Network_Socket_Open_Ex (pHost, sUrl, "");
}

HSOCKET Network_Socket_Open_Ex (HOST* pHost, const char* sUrl, const char* sProtocol)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_NETWORK, kSNEEZE_ABI_METHOD_NETWORK_SOCKET_OPEN);
   Packet_Write_Qword (&Packet, pHost->twFabricIx);
   Packet_Write_Text  (&Packet, sUrl);
   Packet_Write_Text  (&Packet, sProtocol);

   return (HSOCKET) Packet_Send (&Packet);
}

// The three shapes every socket method past the open takes, mirroring REQUEST's:
// a handle-only scalar, an out-buffer read, and the probe-then-reread string.
static int64_t Socket_Scalar (HSOCKET pSocket, uint16_t wMethod)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_NETWORK, wMethod);
   Packet_Write_Qword (&Packet, pSocket);

   return Packet_Send (&Packet);
}

static int64_t Socket_Value_Into (HSOCKET pSocket, uint16_t wMethod, uint8_t* aByte, int32_t nSize)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_NETWORK, wMethod);
   Packet_Write_Qword (&Packet, pSocket);
   Packet_Write_Bytes (&Packet, aByte, nSize);

   return Packet_Send (&Packet);
}

static char* Socket_Value_Get (HSOCKET pSocket, uint16_t wMethod)
{
   char*    sResult   = NULL;
   int32_t  nCapacity = 256;
   uint8_t* aByte     = (uint8_t*) malloc ((size_t) nCapacity);

   if (aByte != NULL)
   {
      int64_t nProbe = Socket_Value_Into (pSocket, wMethod, aByte, nCapacity);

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

               int64_t nAgain = Socket_Value_Into (pSocket, wMethod, aByte, nCapacity);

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

static bool Socket_Issue (HSOCKET pSocket, uint16_t wMethod, const uint8_t* aByte, int32_t nSize)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_NETWORK, wMethod);
   Packet_Write_Qword (&Packet, pSocket);
   Packet_Write_Bytes (&Packet, aByte, nSize);

   return Packet_Send (&Packet) != 0;
}

bool Socket_Send_Text (HSOCKET pSocket, const char* sText)
{
   return Socket_Issue (pSocket, kSNEEZE_ABI_METHOD_NETWORK_SOCKET_SEND_TEXT, (const uint8_t*) sText, (sText != NULL) ? (int32_t) strlen (sText) : 0);
}

bool Socket_Send_Bytes (HSOCKET pSocket, const uint8_t* aByte, int32_t nSize)
{
   return Socket_Issue (pSocket, kSNEEZE_ABI_METHOD_NETWORK_SOCKET_SEND_BINARY, aByte, nSize);
}

bool Socket_Close (HSOCKET pSocket, int32_t nCode, const char* sReason)
{
   SNEEZE_PACKET Packet;

   Packet_New          (&Packet, kSNEEZE_ABI_TYPE_NETWORK, kSNEEZE_ABI_METHOD_NETWORK_SOCKET_CLOSE);
   Packet_Write_Qword  (&Packet, pSocket);
   Packet_Write_Number (&Packet, nCode);
   Packet_Write_Text   (&Packet, sReason);

   return Packet_Send (&Packet) != 0;
}

bool Socket_Free (HSOCKET pSocket)
{
   return Socket_Scalar (pSocket, kSNEEZE_ABI_METHOD_NETWORK_SOCKET_FREE) != 0;
}

enum eSNEEZE_ABI_SOCKET_STATE Socket_State (HSOCKET pSocket)
{
   return (enum eSNEEZE_ABI_SOCKET_STATE) Socket_Scalar (pSocket, kSNEEZE_ABI_METHOD_NETWORK_SOCKET_STATE);
}

int64_t Socket_Buffered (HSOCKET pSocket) { return Socket_Scalar (pSocket, kSNEEZE_ABI_METHOD_NETWORK_SOCKET_BUFFERED); }
bool    Socket_IsValid  (HSOCKET pSocket) { return pSocket != 0; }

char* Socket_Url      (HSOCKET pSocket) { return Socket_Value_Get (pSocket, kSNEEZE_ABI_METHOD_NETWORK_SOCKET_URL); }
char* Socket_Protocol (HSOCKET pSocket) { return Socket_Value_Get (pSocket, kSNEEZE_ABI_METHOD_NETWORK_SOCKET_PROTOCOL); }
char* Socket_Error    (HSOCKET pSocket) { return Socket_Value_Get (pSocket, kSNEEZE_ABI_METHOD_NETWORK_SOCKET_ERROR); }

// A message is only taken once it has somewhere to fit, so the size query first
// is not merely an optimization - it is what keeps a message that would not fit
// from being consumed and lost.
uint8_t* Socket_Recv (HSOCKET pSocket, int32_t* pnSize)
{
   uint8_t* aResult = NULL;
   int32_t  nSize   = 0;
   int64_t  nNeeded = Socket_Value_Into (pSocket, kSNEEZE_ABI_METHOD_NETWORK_SOCKET_RECV, NULL, 0);

   if (nNeeded > 0)
   {
      uint8_t* aByte = (uint8_t*) malloc ((size_t) nNeeded);

      if (aByte != NULL)
      {
         int64_t nRead = Socket_Value_Into (pSocket, kSNEEZE_ABI_METHOD_NETWORK_SOCKET_RECV, aByte, (int32_t) nNeeded);

         if (nRead > 0)
         {
            aResult = aByte;
            nSize   = (nRead < nNeeded) ? (int32_t) nRead : (int32_t) nNeeded;
         }
         else
         {
            free (aByte);
         }
      }
   }

   if (pnSize != NULL)
   {
      *pnSize = nSize;
   }

   return aResult;
}

char* Socket_Recv_Text (HSOCKET pSocket)
{
   char*    sResult = NULL;
   int32_t  nSize   = 0;
   uint8_t* aData   = Socket_Recv (pSocket, &nSize);

   if (aData != NULL)
   {
      char* sText = (char*) malloc ((size_t) nSize + 1);

      if (sText != NULL)
      {
         memcpy (sText, aData, (size_t) nSize);
         sText[nSize] = '\0';
         sResult      = sText;
      }

      free (aData);
   }

   return sResult;
}

// ---------------------------------------------------------------------------
// IO - one Socket.IO connection. Open hands back an HIO (0 = refused). The URL
// must be an absolute http:// or https:// URL and is not resolved.
// ---------------------------------------------------------------------------

HIO Network_Io_Open (HOST* pHost, const char* sUrl)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_NETWORK, kSNEEZE_ABI_METHOD_NETWORK_IO_OPEN);
   Packet_Write_Qword (&Packet, pHost->twFabricIx);
   Packet_Write_Text  (&Packet, sUrl);

   return (HIO) Packet_Send (&Packet);
}

static int64_t Io_Scalar (HIO pIo, uint16_t wMethod)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_NETWORK, wMethod);
   Packet_Write_Qword (&Packet, pIo);

   return Packet_Send (&Packet);
}

static int64_t Io_Value_Into (HIO pIo, uint16_t wMethod, uint8_t* aByte, int32_t nSize)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_NETWORK, wMethod);
   Packet_Write_Qword (&Packet, pIo);
   Packet_Write_Bytes (&Packet, aByte, nSize);

   return Packet_Send (&Packet);
}

static char* Io_Value_Get (HIO pIo, uint16_t wMethod)
{
   char*    sResult   = NULL;
   int32_t  nCapacity = 256;
   uint8_t* aByte     = (uint8_t*) malloc ((size_t) nCapacity);

   if (aByte != NULL)
   {
      int64_t nProbe = Io_Value_Into (pIo, wMethod, aByte, nCapacity);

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

               int64_t nAgain = Io_Value_Into (pIo, wMethod, aByte, nCapacity);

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

static bool Io_Issue (HIO pIo, uint16_t wMethod, const char* sEvent, const uint8_t* aByte, int32_t nSize, bool bAck, uint64_t qwParam)
{
   SNEEZE_PACKET Packet;

   Packet_New         (&Packet, kSNEEZE_ABI_TYPE_NETWORK, wMethod);
   Packet_Write_Qword (&Packet, pIo);
   Packet_Write_Text  (&Packet, sEvent);
   Packet_Write_Bytes (&Packet, aByte, nSize);

   if (bAck)
   {
      Packet_Write_Qword (&Packet, qwParam);
   }

   return Packet_Send (&Packet) != 0;
}

static uint8_t* Io_Pop (HIO pIo, uint16_t wMethod, int32_t* pnSize)
{
   uint8_t* aResult = NULL;
   int32_t  nSize   = 0;
   int64_t  nNeeded = Io_Value_Into (pIo, wMethod, NULL, 0);

   if (nNeeded > 0)
   {
      uint8_t* aByte = (uint8_t*) malloc ((size_t) nNeeded);

      if (aByte != NULL)
      {
         int64_t nRead = Io_Value_Into (pIo, wMethod, aByte, (int32_t) nNeeded);

         if (nRead > 0)
         {
            aResult = aByte;
            nSize   = (nRead < nNeeded) ? (int32_t) nRead : (int32_t) nNeeded;
         }
         else
         {
            free (aByte);
         }
      }
   }

   if (pnSize != NULL)
   {
      *pnSize = nSize;
   }

   return aResult;
}

static char* Io_Pop_Text (HIO pIo, uint16_t wMethod)
{
   char*    sResult = NULL;
   int32_t  nSize   = 0;
   uint8_t* aData   = Io_Pop (pIo, wMethod, &nSize);

   if (aData != NULL)
   {
      char* sText = (char*) malloc ((size_t) nSize + 1);

      if (sText != NULL)
      {
         memcpy (sText, aData, (size_t) nSize);
         sText[nSize] = '\0';
         sResult      = sText;
      }

      free (aData);
   }

   return sResult;
}

bool Io_Emit_Text (HIO pIo, const char* sEvent, const char* sText)
{
   return Io_Issue (pIo, kSNEEZE_ABI_METHOD_NETWORK_IO_EMIT_TEXT, sEvent, (const uint8_t*) sText, (sText != NULL) ? (int32_t) strlen (sText) : 0, false, 0);
}

bool Io_Emit_Bytes (HIO pIo, const char* sEvent, const uint8_t* aByte, int32_t nSize)
{
   return Io_Issue (pIo, kSNEEZE_ABI_METHOD_NETWORK_IO_EMIT_BINARY, sEvent, aByte, nSize, false, 0);
}

bool Io_Emit_Text_Ex (HIO pIo, const char* sEvent, const char* sText, uint64_t qwParam)
{
   return Io_Issue (pIo, kSNEEZE_ABI_METHOD_NETWORK_IO_EMIT_TEXT_EX, sEvent, (const uint8_t*) sText, (sText != NULL) ? (int32_t) strlen (sText) : 0, true, qwParam);
}

bool Io_Emit_Bytes_Ex (HIO pIo, const char* sEvent, const uint8_t* aByte, int32_t nSize, uint64_t qwParam)
{
   return Io_Issue (pIo, kSNEEZE_ABI_METHOD_NETWORK_IO_EMIT_BINARY_EX, sEvent, aByte, nSize, true, qwParam);
}

bool Io_Close (HIO pIo)
{
   return Io_Scalar (pIo, kSNEEZE_ABI_METHOD_NETWORK_IO_CLOSE) != 0;
}

bool Io_Free (HIO pIo)
{
   return Io_Scalar (pIo, kSNEEZE_ABI_METHOD_NETWORK_IO_FREE) != 0;
}

enum eSNEEZE_ABI_IO_STATE Io_State (HIO pIo)
{
   return (enum eSNEEZE_ABI_IO_STATE) Io_Scalar (pIo, kSNEEZE_ABI_METHOD_NETWORK_IO_STATE);
}

int64_t Io_Buffered (HIO pIo) { return Io_Scalar (pIo, kSNEEZE_ABI_METHOD_NETWORK_IO_BUFFERED); }
bool    Io_IsValid  (HIO pIo) { return pIo != 0; }

char* Io_Url        (HIO pIo) { return Io_Value_Get (pIo, kSNEEZE_ABI_METHOD_NETWORK_IO_URL); }
char* Io_Error      (HIO pIo) { return Io_Value_Get (pIo, kSNEEZE_ABI_METHOD_NETWORK_IO_ERROR); }
char* Io_Recv_Event (HIO pIo) { return Io_Value_Get (pIo, kSNEEZE_ABI_METHOD_NETWORK_IO_RECV_EVENT); }

uint8_t* Io_Recv (HIO pIo, int32_t* pnSize)
{
   return Io_Pop (pIo, kSNEEZE_ABI_METHOD_NETWORK_IO_RECV, pnSize);
}

char* Io_Recv_Text (HIO pIo)
{
   return Io_Pop_Text (pIo, kSNEEZE_ABI_METHOD_NETWORK_IO_RECV);
}

uint8_t* Io_Recv_Ack (HIO pIo, int32_t* pnSize)
{
   return Io_Pop (pIo, kSNEEZE_ABI_METHOD_NETWORK_IO_RECV_ACK, pnSize);
}

char* Io_Recv_Ack_Text (HIO pIo)
{
   return Io_Pop_Text (pIo, kSNEEZE_ABI_METHOD_NETWORK_IO_RECV_ACK);
}
