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

// The single host import (Sneeze.Call) and the packet writer that feeds it.
// Internal to the SDK - mirrors sdk/rust/src/ffi.rs.

#ifndef SNEEZE_FFI_H
#define SNEEZE_FFI_H

#include <stdint.h>

// Every current packet is a tiny header plus a handful of scalar fields; strings
// and blobs travel as (offset, length) pairs into guest memory, never inlined,
// so the largest packet is well under this. (Header 8 + qword 8 + three doubles
// 24 = 40 bytes for the biggest, a node transform.)
#define SNEEZE_PACKET_CAPACITY      64

// The one guest -> host crossover. The guest packs a request into its own linear
// memory and passes (offset, size); the host reads the header, routes on
// (wType, wMethod), and returns an i64.
int64_t CallHost (int32_t nOffset, int32_t nSize);

// Builds one request packet: an 8-byte header (wType, wMethod, dwSize) followed
// by little-endian scalar fields. Send patches the size and calls the host. The
// buffer lives on the caller's stack (which is guest linear memory), so it is a
// valid (offset, size) for the synchronous Call.
typedef struct tagSNEEZE_PACKET
{
   uint8_t                                                  aByte[SNEEZE_PACKET_CAPACITY];
   uint32_t                                                 nLength;
}
SNEEZE_PACKET;

void    Packet_New         (SNEEZE_PACKET* pPacket, uint16_t wType, uint16_t wMethod);
void    Packet_Write_Qword (SNEEZE_PACKET* pPacket, uint64_t qwValue);
void    Packet_Write_Number(SNEEZE_PACKET* pPacket, int32_t nValue);
void    Packet_Write_Double(SNEEZE_PACKET* pPacket, double dValue);
void    Packet_Write_Bytes (SNEEZE_PACKET* pPacket, const void* pByte, int32_t nLength);
void    Packet_Write_Text  (SNEEZE_PACKET* pPacket, const char* sText);
int64_t Packet_Send        (SNEEZE_PACKET* pPacket);

#endif // SNEEZE_FFI_H
