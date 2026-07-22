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

#include <string.h>
#include <stdint.h>

#include "sneeze_ffi.h"

// The one guest -> host import, from the "Sneeze" module. The engine reads the
// packet header at (nOffset, nSize) and routes on (wType, wMethod).
__attribute__ ((import_module ("Sneeze"), import_name ("Call")))
extern int64_t Sneeze_Call (int32_t nOffset, int32_t nSize);

int64_t CallHost (int32_t nOffset, int32_t nSize)
{
   return Sneeze_Call (nOffset, nSize);
}

// WASM is little-endian, so every scalar is appended by a straight byte copy of
// its native representation - the wire order the ABI specifies.

void Packet_New (SNEEZE_PACKET* pPacket, uint16_t wType, uint16_t wMethod)
{
   uint32_t dwSize = 0;                                     // patched in Packet_Send

   pPacket->nLength = 0;

   memcpy (pPacket->aByte + 0, &wType,   2);
   memcpy (pPacket->aByte + 2, &wMethod, 2);
   memcpy (pPacket->aByte + 4, &dwSize,  4);

   pPacket->nLength = 8;
}

void Packet_Write_Qword (SNEEZE_PACKET* pPacket, uint64_t qwValue)
{
   memcpy (pPacket->aByte + pPacket->nLength, &qwValue, 8);
   pPacket->nLength += 8;
}

void Packet_Write_Number (SNEEZE_PACKET* pPacket, int32_t nValue)
{
   memcpy (pPacket->aByte + pPacket->nLength, &nValue, 4);
   pPacket->nLength += 4;
}

void Packet_Write_Double (SNEEZE_PACKET* pPacket, double dValue)
{
   memcpy (pPacket->aByte + pPacket->nLength, &dValue, 8);
   pPacket->nLength += 8;
}

// A blob argument is not copied into the packet; the guest writes its
// (offset, length) into guest memory and the referenced buffer must outlive Send
// (it always does - the caller holds it across the synchronous Call).
void Packet_Write_Bytes (SNEEZE_PACKET* pPacket, const void* pByte, int32_t nLength)
{
   int32_t nOffset = (int32_t) (uint32_t) (uintptr_t) pByte;

   Packet_Write_Number (pPacket, nOffset);
   Packet_Write_Number (pPacket, nLength);
}

void Packet_Write_Text (SNEEZE_PACKET* pPacket, const char* sText)
{
   const char* sSafe   = (sText != NULL) ? sText : "";
   int32_t     nLength = (int32_t) strlen (sSafe);

   Packet_Write_Bytes (pPacket, sSafe, nLength);
}

int64_t Packet_Send (SNEEZE_PACKET* pPacket)
{
   uint32_t dwSize  = pPacket->nLength - 8;
   int32_t  nOffset = (int32_t) (uint32_t) (uintptr_t) pPacket->aByte;

   memcpy (pPacket->aByte + 4, &dwSize, 4);

   return CallHost (nOffset, (int32_t) pPacket->nLength);
}
