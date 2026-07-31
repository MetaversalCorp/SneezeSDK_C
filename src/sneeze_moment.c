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

// MOMENT - the guest-resident wall-clock value produced by CHRONO. The host
// owns all civil breakdown / formatting / parsing; the guest caches the filled
// SNEEZE_ABI_MOMENT and reads it locally. Mirrors SneezeSDK/Rust/src/moment.rs.

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include "sneeze.h"
#include "sneeze_ffi.h"

// 100 ns units per derived sub-second grain. 1/64 s and 1 ms both divide 100 ns
// evenly (but not each other), so dwFraction round-trips both.
#define HNS_PER_TICK      156250                             // 1/64 s
#define HNS_PER_MS        10000                              // 1 ms

// CHRONO_MOMENT eSource discriminant.
#define SOURCE_TIME       0                                  // tm (1/64 s since 1601)
#define SOURCE_DATE       1                                  // dt (Unix ms)

// The reserved twFabricIx in every civil CHRONO call is 0: clocks and calendar
// logic are global, so a MOMENT needs no fabric to fill or normalize itself.
#define FABRIC_NONE       0

// ---------------------------------------------------------------------------
// Small string helpers. The formatters always hand back a malloc'd,
// NUL-terminated buffer (never NULL), so the caller's free() is unconditional.
// ---------------------------------------------------------------------------

static char* String_Empty (void)
{
   char* sResult = (char*) malloc (1);

   if (sResult != NULL)
   {
      sResult[0] = '\0';
   }

   return sResult;
}

static char* String_Copy (const uint8_t* aByte, size_t nCount)
{
   char* sResult = (char*) malloc (nCount + 1);

   if (sResult != NULL)
   {
      memcpy (sResult, aByte, nCount);
      sResult[nCount] = '\0';
   }

   return sResult;
}

// ---------------------------------------------------------------------------
// Internal host crossings. Each rewrites the whole MOMENT in place; the host is
// the sole owner of scalar <-> civil conversion and overflow normalization.
// ---------------------------------------------------------------------------

static void Moment_Scalar (SNEEZE_MOMENT* pMoment, int32_t eSource, int64_t qwValue)
{
   SNEEZE_PACKET Packet;

   Packet_New          (&Packet, kSNEEZE_ABI_TYPE_CHRONO, kSNEEZE_ABI_METHOD_CHRONO_MOMENT);
   Packet_Write_Qword  (&Packet, FABRIC_NONE);
   Packet_Write_Number (&Packet, eSource);
   Packet_Write_Qword  (&Packet, (uint64_t) qwValue);
   Packet_Write_Bytes  (&Packet, pMoment, SNEEZE_ABI_MOMENT_SIZE);

   Packet_Send (&Packet);
}

static void Moment_Set_Civil (SNEEZE_MOMENT* pMoment, int32_t eZone, int32_t nYear, int32_t nMonth, int32_t nDay, int32_t nHour, int32_t nMinute, int32_t nSecond, int32_t nFraction)
{
   SNEEZE_PACKET Packet;

   Packet_New          (&Packet, kSNEEZE_ABI_TYPE_CHRONO, kSNEEZE_ABI_METHOD_CHRONO_SET);
   Packet_Write_Qword  (&Packet, FABRIC_NONE);
   Packet_Write_Number (&Packet, eZone);
   Packet_Write_Number (&Packet, nYear);
   Packet_Write_Number (&Packet, nMonth);
   Packet_Write_Number (&Packet, nDay);
   Packet_Write_Number (&Packet, nHour);
   Packet_Write_Number (&Packet, nMinute);
   Packet_Write_Number (&Packet, nSecond);
   Packet_Write_Number (&Packet, nFraction);
   Packet_Write_Bytes  (&Packet, pMoment, SNEEZE_ABI_MOMENT_SIZE);

   Packet_Send (&Packet);
}

static int64_t Moment_Format_Into (const SNEEZE_MOMENT* pMoment, enum eSNEEZE_ABI_CHRONO_ZONE eZone, const char* sSpec, uint8_t* aByte, int32_t nSize)
{
   SNEEZE_PACKET Packet;

   Packet_New          (&Packet, kSNEEZE_ABI_TYPE_CHRONO, kSNEEZE_ABI_METHOD_CHRONO_FORMAT);
   Packet_Write_Qword  (&Packet, FABRIC_NONE);
   Packet_Write_Number (&Packet, (int32_t) eZone);
   Packet_Write_Text   (&Packet, sSpec);
   Packet_Write_Bytes  (&Packet, pMoment, SNEEZE_ABI_MOMENT_SIZE);
   Packet_Write_Bytes  (&Packet, aByte, nSize);

   return Packet_Send (&Packet);
}

// ---------------------------------------------------------------------------
// Construction. A fresh MOMENT is the zeroed invalid sentinel until a host fill
// stamps it.
// ---------------------------------------------------------------------------

SNEEZE_MOMENT Moment_Null (void)
{
   SNEEZE_MOMENT Moment;

   memset (&Moment, 0, sizeof (Moment));

   return Moment;
}

SNEEZE_MOMENT Moment_From_Time (int64_t tm)
{
   SNEEZE_MOMENT Moment = Moment_Null ();

   Moment_Scalar (&Moment, SOURCE_TIME, tm);

   return Moment;
}

SNEEZE_MOMENT Moment_From_Date (int64_t dt)
{
   SNEEZE_MOMENT Moment = Moment_Null ();

   Moment_Scalar (&Moment, SOURCE_DATE, dt);

   return Moment;
}

SNEEZE_MOMENT Moment_From_Parts (int32_t nYear, int32_t nMonth, int32_t nDay, int32_t nHour, int32_t nMinute, int32_t nSecond, enum eSNEEZE_ABI_CHRONO_ZONE eZone)
{
   SNEEZE_MOMENT Moment = Moment_Null ();

   Moment_Set_Civil (&Moment, (int32_t) eZone, nYear, nMonth, nDay, nHour, nMinute, nSecond, 0);

   return Moment;
}

SNEEZE_MOMENT Moment_Parse (const char* sText, enum eSNEEZE_ABI_CHRONO_ZONE eZone)
{
   SNEEZE_MOMENT Moment = Moment_Null ();
   SNEEZE_PACKET Packet;

   Packet_New          (&Packet, kSNEEZE_ABI_TYPE_CHRONO, kSNEEZE_ABI_METHOD_CHRONO_PARSE);
   Packet_Write_Qword  (&Packet, FABRIC_NONE);
   Packet_Write_Number (&Packet, (int32_t) eZone);
   Packet_Write_Text   (&Packet, sText);
   Packet_Write_Bytes  (&Packet, &Moment, SNEEZE_ABI_MOMENT_SIZE);

   Packet_Send (&Packet);

   return Moment;
}

// ---------------------------------------------------------------------------
// Validity + raw scalars.
// ---------------------------------------------------------------------------

bool    Moment_IsValid     (const SNEEZE_MOMENT* pMoment) { return pMoment->Local.bMonth != 0; }
int64_t Moment_Time        (const SNEEZE_MOMENT* pMoment) { return pMoment->tm; }
int64_t Moment_Date        (const SNEEZE_MOMENT* pMoment) { return pMoment->dt; }
int32_t Moment_Zone_Offset (const SNEEZE_MOMENT* pMoment) { return pMoment->nOffset; }

// ---------------------------------------------------------------------------
// Local calendar accessors (JS Date getFullYear/getMonth/... family).
// ---------------------------------------------------------------------------

int32_t Moment_Year    (const SNEEZE_MOMENT* pMoment) { return (int32_t)  pMoment->Local.wYear; }
int32_t Moment_Month   (const SNEEZE_MOMENT* pMoment) { return (int32_t)  pMoment->Local.bMonth; }
int32_t Moment_Day     (const SNEEZE_MOMENT* pMoment) { return (int32_t)  pMoment->Local.bDay; }
int32_t Moment_Weekday (const SNEEZE_MOMENT* pMoment) { return (int32_t)  pMoment->Local.bWeekday; }
int32_t Moment_Hour    (const SNEEZE_MOMENT* pMoment) { return (int32_t)  pMoment->Local.bHour; }
int32_t Moment_Minute  (const SNEEZE_MOMENT* pMoment) { return (int32_t)  pMoment->Local.bMinute; }
int32_t Moment_Second  (const SNEEZE_MOMENT* pMoment) { return (int32_t)  pMoment->Local.bSecond; }
int32_t Moment_Milli   (const SNEEZE_MOMENT* pMoment) { return (int32_t) (pMoment->Local.dwFraction / HNS_PER_MS); }
int32_t Moment_Tick    (const SNEEZE_MOMENT* pMoment) { return (int32_t) (pMoment->Local.dwFraction / HNS_PER_TICK); }

// ---------------------------------------------------------------------------
// UTC calendar accessors (JS Date getUTCFullYear/... family).
// ---------------------------------------------------------------------------

int32_t Moment_Year_Utc    (const SNEEZE_MOMENT* pMoment) { return (int32_t)  pMoment->Utc.wYear; }
int32_t Moment_Month_Utc   (const SNEEZE_MOMENT* pMoment) { return (int32_t)  pMoment->Utc.bMonth; }
int32_t Moment_Day_Utc     (const SNEEZE_MOMENT* pMoment) { return (int32_t)  pMoment->Utc.bDay; }
int32_t Moment_Weekday_Utc (const SNEEZE_MOMENT* pMoment) { return (int32_t)  pMoment->Utc.bWeekday; }
int32_t Moment_Hour_Utc    (const SNEEZE_MOMENT* pMoment) { return (int32_t)  pMoment->Utc.bHour; }
int32_t Moment_Minute_Utc  (const SNEEZE_MOMENT* pMoment) { return (int32_t)  pMoment->Utc.bMinute; }
int32_t Moment_Second_Utc  (const SNEEZE_MOMENT* pMoment) { return (int32_t)  pMoment->Utc.bSecond; }
int32_t Moment_Milli_Utc   (const SNEEZE_MOMENT* pMoment) { return (int32_t) (pMoment->Utc.dwFraction / HNS_PER_MS); }
int32_t Moment_Tick_Utc    (const SNEEZE_MOMENT* pMoment) { return (int32_t) (pMoment->Utc.dwFraction / HNS_PER_TICK); }

// ---------------------------------------------------------------------------
// Local mutators (JS Date set* family). Each substitutes one component into the
// cached local breakdown and re-sends the whole set.
// ---------------------------------------------------------------------------

void Moment_Year_Set   (SNEEZE_MOMENT* pMoment, int32_t nYear)   { SNEEZE_ABI_CIVIL c = pMoment->Local; Moment_Set_Civil (pMoment, kSNEEZE_ABI_CHRONO_ZONE_LOCAL,   nYear, c.bMonth, c.bDay, c.bHour, c.bMinute, c.bSecond, (int32_t) c.dwFraction); }
void Moment_Month_Set  (SNEEZE_MOMENT* pMoment, int32_t nMonth)  { SNEEZE_ABI_CIVIL c = pMoment->Local; Moment_Set_Civil (pMoment, kSNEEZE_ABI_CHRONO_ZONE_LOCAL, c.wYear,   nMonth, c.bDay, c.bHour, c.bMinute, c.bSecond, (int32_t) c.dwFraction); }
void Moment_Day_Set    (SNEEZE_MOMENT* pMoment, int32_t nDay)    { SNEEZE_ABI_CIVIL c = pMoment->Local; Moment_Set_Civil (pMoment, kSNEEZE_ABI_CHRONO_ZONE_LOCAL, c.wYear, c.bMonth,   nDay, c.bHour, c.bMinute, c.bSecond, (int32_t) c.dwFraction); }
void Moment_Hour_Set   (SNEEZE_MOMENT* pMoment, int32_t nHour)   { SNEEZE_ABI_CIVIL c = pMoment->Local; Moment_Set_Civil (pMoment, kSNEEZE_ABI_CHRONO_ZONE_LOCAL, c.wYear, c.bMonth, c.bDay,   nHour, c.bMinute, c.bSecond, (int32_t) c.dwFraction); }
void Moment_Minute_Set (SNEEZE_MOMENT* pMoment, int32_t nMinute) { SNEEZE_ABI_CIVIL c = pMoment->Local; Moment_Set_Civil (pMoment, kSNEEZE_ABI_CHRONO_ZONE_LOCAL, c.wYear, c.bMonth, c.bDay, c.bHour,   nMinute, c.bSecond, (int32_t) c.dwFraction); }
void Moment_Second_Set (SNEEZE_MOMENT* pMoment, int32_t nSecond) { SNEEZE_ABI_CIVIL c = pMoment->Local; Moment_Set_Civil (pMoment, kSNEEZE_ABI_CHRONO_ZONE_LOCAL, c.wYear, c.bMonth, c.bDay, c.bHour, c.bMinute,   nSecond, (int32_t) c.dwFraction); }
void Moment_Milli_Set  (SNEEZE_MOMENT* pMoment, int32_t nMilli)  { SNEEZE_ABI_CIVIL c = pMoment->Local; Moment_Set_Civil (pMoment, kSNEEZE_ABI_CHRONO_ZONE_LOCAL, c.wYear, c.bMonth, c.bDay, c.bHour, c.bMinute, c.bSecond, nMilli  * HNS_PER_MS); }
void Moment_Tick_Set   (SNEEZE_MOMENT* pMoment, int32_t nTick)   { SNEEZE_ABI_CIVIL c = pMoment->Local; Moment_Set_Civil (pMoment, kSNEEZE_ABI_CHRONO_ZONE_LOCAL, c.wYear, c.bMonth, c.bDay, c.bHour, c.bMinute, c.bSecond, nTick * HNS_PER_TICK); }

// ---------------------------------------------------------------------------
// UTC mutators (JS Date setUTC* family).
// ---------------------------------------------------------------------------

void Moment_Year_Utc_Set   (SNEEZE_MOMENT* pMoment, int32_t nYear)   { SNEEZE_ABI_CIVIL c = pMoment->Utc; Moment_Set_Civil (pMoment, kSNEEZE_ABI_CHRONO_ZONE_UTC,   nYear, c.bMonth, c.bDay, c.bHour, c.bMinute, c.bSecond, (int32_t) c.dwFraction); }
void Moment_Month_Utc_Set  (SNEEZE_MOMENT* pMoment, int32_t nMonth)  { SNEEZE_ABI_CIVIL c = pMoment->Utc; Moment_Set_Civil (pMoment, kSNEEZE_ABI_CHRONO_ZONE_UTC, c.wYear,   nMonth, c.bDay, c.bHour, c.bMinute, c.bSecond, (int32_t) c.dwFraction); }
void Moment_Day_Utc_Set    (SNEEZE_MOMENT* pMoment, int32_t nDay)    { SNEEZE_ABI_CIVIL c = pMoment->Utc; Moment_Set_Civil (pMoment, kSNEEZE_ABI_CHRONO_ZONE_UTC, c.wYear, c.bMonth,   nDay, c.bHour, c.bMinute, c.bSecond, (int32_t) c.dwFraction); }
void Moment_Hour_Utc_Set   (SNEEZE_MOMENT* pMoment, int32_t nHour)   { SNEEZE_ABI_CIVIL c = pMoment->Utc; Moment_Set_Civil (pMoment, kSNEEZE_ABI_CHRONO_ZONE_UTC, c.wYear, c.bMonth, c.bDay,   nHour, c.bMinute, c.bSecond, (int32_t) c.dwFraction); }
void Moment_Minute_Utc_Set (SNEEZE_MOMENT* pMoment, int32_t nMinute) { SNEEZE_ABI_CIVIL c = pMoment->Utc; Moment_Set_Civil (pMoment, kSNEEZE_ABI_CHRONO_ZONE_UTC, c.wYear, c.bMonth, c.bDay, c.bHour,   nMinute, c.bSecond, (int32_t) c.dwFraction); }
void Moment_Second_Utc_Set (SNEEZE_MOMENT* pMoment, int32_t nSecond) { SNEEZE_ABI_CIVIL c = pMoment->Utc; Moment_Set_Civil (pMoment, kSNEEZE_ABI_CHRONO_ZONE_UTC, c.wYear, c.bMonth, c.bDay, c.bHour, c.bMinute,   nSecond, (int32_t) c.dwFraction); }
void Moment_Milli_Utc_Set  (SNEEZE_MOMENT* pMoment, int32_t nMilli)  { SNEEZE_ABI_CIVIL c = pMoment->Utc; Moment_Set_Civil (pMoment, kSNEEZE_ABI_CHRONO_ZONE_UTC, c.wYear, c.bMonth, c.bDay, c.bHour, c.bMinute, c.bSecond, nMilli * HNS_PER_MS); }
void Moment_Tick_Utc_Set   (SNEEZE_MOMENT* pMoment, int32_t nTick)   { SNEEZE_ABI_CIVIL c = pMoment->Utc; Moment_Set_Civil (pMoment, kSNEEZE_ABI_CHRONO_ZONE_UTC, c.wYear, c.bMonth, c.bDay, c.bHour, c.bMinute, c.bSecond, nTick  * HNS_PER_TICK); }

void Moment_Date_Set (SNEEZE_MOMENT* pMoment, int64_t dt) { Moment_Scalar (pMoment, SOURCE_DATE, dt); }

// ---------------------------------------------------------------------------
// Formatting.
// ---------------------------------------------------------------------------

char* Moment_String_Iso (const SNEEZE_MOMENT* pMoment)
{
   char     aText[40];
   uint32_t nMs    = pMoment->Utc.dwFraction / HNS_PER_MS;
   int      nCount = snprintf (aText, sizeof (aText), "%04d-%02d-%02dT%02d:%02d:%02d.%03uZ", (int) pMoment->Utc.wYear, (int) pMoment->Utc.bMonth, (int) pMoment->Utc.bDay, (int) pMoment->Utc.bHour, (int) pMoment->Utc.bMinute, (int) pMoment->Utc.bSecond, nMs);

   return (nCount > 0) ? String_Copy ((const uint8_t*) aText, (size_t) nCount) : String_Empty ();
}

char* Moment_Json (const SNEEZE_MOMENT* pMoment) { return Moment_String_Iso (pMoment); }

char* Moment_Format (const SNEEZE_MOMENT* pMoment, enum eSNEEZE_ABI_CHRONO_ZONE eZone, const char* sSpec)
{
   char*    sResult   = NULL;
   int32_t  nCapacity = 64;
   uint8_t* aByte     = (uint8_t*) malloc ((size_t) nCapacity);

   if (aByte != NULL)
   {
      int64_t nProbe = Moment_Format_Into (pMoment, eZone, sSpec, aByte, nCapacity);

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

               int64_t nAgain = Moment_Format_Into (pMoment, eZone, sSpec, aByte, nCapacity);

               if (nAgain > 0) { nSizeNeeded = nAgain; }
               else            { bValid      = false;  }
            }
            else
            {
               bValid = false;
            }
         }

         if (bValid)
         {
            int32_t nCount = (nSizeNeeded < (int64_t) nCapacity) ? (int32_t) nSizeNeeded : nCapacity;

            sResult = String_Copy (aByte, (size_t) nCount);
         }
      }

      free (aByte);
   }

   return (sResult != NULL) ? sResult : String_Empty ();
}

char* Moment_String (const SNEEZE_MOMENT* pMoment)
{
   return Moment_Format (pMoment, kSNEEZE_ABI_CHRONO_ZONE_LOCAL, "");
}

char* Moment_String_Utc (const SNEEZE_MOMENT* pMoment)
{
   return Moment_Format (pMoment, kSNEEZE_ABI_CHRONO_ZONE_UTC,   "");
}
