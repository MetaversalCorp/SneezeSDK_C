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

// MOMENT - the guest-resident instant produced by CHRONO. The host owns every
// conversion, breakdown, format and parse; the guest caches the filled
// SNEEZE_ABI_MOMENT and reads it locally. Mirrors SneezeSDK/Rust/src/moment.rs.

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include "sneeze.h"
#include "sneeze_ffi.h"

// 100 ns units per civil sub-second grain. 1/64 s and 1 ms both divide 100 ns
// evenly (but not each other), so dwFraction holds both exactly.
#define HNS_PER_TICK      156250                             // 1/64 s
#define HNS_PER_MS        10000                              // 1 ms

// The reserved twFabricIx in every CHRONO call is 0: clocks and calendars are
// global, so a MOMENT needs no fabric to fill or normalize itself.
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
// the sole owner of every conversion and of field normalization.
// ---------------------------------------------------------------------------

static void Moment_Scale_Set (SNEEZE_MOMENT* pMoment, enum eSNEEZE_ABI_CHRONO_SCALE eScale, int64_t nTime)
{
   SNEEZE_PACKET Packet;

   Packet_New          (&Packet, kSNEEZE_ABI_TYPE_CHRONO, kSNEEZE_ABI_METHOD_CHRONO_MOMENT);
   Packet_Write_Qword  (&Packet, FABRIC_NONE);
   Packet_Write_Number (&Packet, (int32_t) eScale);
   Packet_Write_Qword  (&Packet, (uint64_t) nTime);
   Packet_Write_Bytes  (&Packet, pMoment, SNEEZE_ABI_MOMENT_SIZE);

   Packet_Send (&Packet);
}

static void Moment_Calendar_Set (SNEEZE_MOMENT* pMoment, enum eSNEEZE_ABI_CHRONO_ZONE eZone, int32_t nYear, int32_t nMonth, int32_t nDay, int32_t nHour, int32_t nMinute, int32_t nSecond, int32_t nFraction)
{
   SNEEZE_PACKET Packet;

   Packet_New          (&Packet, kSNEEZE_ABI_TYPE_CHRONO, kSNEEZE_ABI_METHOD_CHRONO_SET);
   Packet_Write_Qword  (&Packet, FABRIC_NONE);
   Packet_Write_Number (&Packet, (int32_t) eZone);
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

SNEEZE_MOMENT Moment_From_Ut (int64_t ut) { SNEEZE_MOMENT Moment = Moment_Null (); Moment_Scale_Set (&Moment, kSNEEZE_ABI_CHRONO_SCALE_UT, ut); return Moment; }
SNEEZE_MOMENT Moment_From_Wt (int64_t wt) { SNEEZE_MOMENT Moment = Moment_Null (); Moment_Scale_Set (&Moment, kSNEEZE_ABI_CHRONO_SCALE_WT, wt); return Moment; }
SNEEZE_MOMENT Moment_From_Tt (int64_t tt) { SNEEZE_MOMENT Moment = Moment_Null (); Moment_Scale_Set (&Moment, kSNEEZE_ABI_CHRONO_SCALE_TT, tt); return Moment; }
SNEEZE_MOMENT Moment_From_Mt (int64_t mt) { SNEEZE_MOMENT Moment = Moment_Null (); Moment_Scale_Set (&Moment, kSNEEZE_ABI_CHRONO_SCALE_MT, mt); return Moment; }

SNEEZE_MOMENT Moment_From_Parts (int32_t nYear, int32_t nMonth, int32_t nDay, int32_t nHour, int32_t nMinute, int32_t nSecond, enum eSNEEZE_ABI_CHRONO_ZONE eZone)
{
   SNEEZE_MOMENT Moment = Moment_Null ();

   Moment_Calendar_Set (&Moment, eZone, nYear, nMonth, nDay, nHour, nMinute, nSecond, 0);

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
// Validity and the four scales.
// ---------------------------------------------------------------------------

bool    Moment_IsValid (const SNEEZE_MOMENT* pMoment) { return pMoment->cvtUtc.bMonth != 0; }
int64_t Moment_Ut      (const SNEEZE_MOMENT* pMoment) { return pMoment->ut; }
int64_t Moment_Wt      (const SNEEZE_MOMENT* pMoment) { return pMoment->wt; }
int64_t Moment_Tt      (const SNEEZE_MOMENT* pMoment) { return pMoment->tt; }
int64_t Moment_Mt      (const SNEEZE_MOMENT* pMoment) { return pMoment->mt; }
int32_t Moment_Zone    (const SNEEZE_MOMENT* pMoment) { return (int32_t) pMoment->cvtLocal.nZone; }

// ---------------------------------------------------------------------------
// Local calendar (JS Date getFullYear/getMonth/... family).
// ---------------------------------------------------------------------------

int32_t Moment_Year    (const SNEEZE_MOMENT* pMoment) { return            pMoment->cvtLocal.nYear; }
int32_t Moment_Month   (const SNEEZE_MOMENT* pMoment) { return (int32_t)  pMoment->cvtLocal.bMonth; }
int32_t Moment_Day     (const SNEEZE_MOMENT* pMoment) { return (int32_t)  pMoment->cvtLocal.bDay; }
int32_t Moment_Weekday (const SNEEZE_MOMENT* pMoment) { return (int32_t)  pMoment->cvtLocal.bWeekday; }
int32_t Moment_Hour    (const SNEEZE_MOMENT* pMoment) { return (int32_t)  pMoment->cvtLocal.bHour; }
int32_t Moment_Minute  (const SNEEZE_MOMENT* pMoment) { return (int32_t)  pMoment->cvtLocal.bMinute; }
int32_t Moment_Second  (const SNEEZE_MOMENT* pMoment) { return (int32_t)  pMoment->cvtLocal.bSecond; }
int32_t Moment_Milli   (const SNEEZE_MOMENT* pMoment) { return (int32_t) (pMoment->cvtLocal.dwFraction / HNS_PER_MS); }
int32_t Moment_Tick    (const SNEEZE_MOMENT* pMoment) { return (int32_t) (pMoment->cvtLocal.dwFraction / HNS_PER_TICK); }

// ---------------------------------------------------------------------------
// UTC calendar (JS Date getUTCFullYear/... family).
// ---------------------------------------------------------------------------

int32_t Moment_Year_Utc    (const SNEEZE_MOMENT* pMoment) { return            pMoment->cvtUtc.nYear; }
int32_t Moment_Month_Utc   (const SNEEZE_MOMENT* pMoment) { return (int32_t)  pMoment->cvtUtc.bMonth; }
int32_t Moment_Day_Utc     (const SNEEZE_MOMENT* pMoment) { return (int32_t)  pMoment->cvtUtc.bDay; }
int32_t Moment_Weekday_Utc (const SNEEZE_MOMENT* pMoment) { return (int32_t)  pMoment->cvtUtc.bWeekday; }
int32_t Moment_Hour_Utc    (const SNEEZE_MOMENT* pMoment) { return (int32_t)  pMoment->cvtUtc.bHour; }
int32_t Moment_Minute_Utc  (const SNEEZE_MOMENT* pMoment) { return (int32_t)  pMoment->cvtUtc.bMinute; }
int32_t Moment_Second_Utc  (const SNEEZE_MOMENT* pMoment) { return (int32_t)  pMoment->cvtUtc.bSecond; }
int32_t Moment_Milli_Utc   (const SNEEZE_MOMENT* pMoment) { return (int32_t) (pMoment->cvtUtc.dwFraction / HNS_PER_MS); }
int32_t Moment_Tick_Utc    (const SNEEZE_MOMENT* pMoment) { return (int32_t) (pMoment->cvtUtc.dwFraction / HNS_PER_TICK); }

// ---------------------------------------------------------------------------
// MTC calendar (the digits of mt).
// ---------------------------------------------------------------------------

int32_t Moment_Year_Mtc      (const SNEEZE_MOMENT* pMoment) { return           pMoment->mvtMtc.nYear; }
int32_t Moment_Month_Mtc     (const SNEEZE_MOMENT* pMoment) { return (int32_t) pMoment->mvtMtc.bMonth; }
int32_t Moment_Day_Mtc       (const SNEEZE_MOMENT* pMoment) { return (int32_t) pMoment->mvtMtc.bDay; }
int32_t Moment_Hour_Mtc      (const SNEEZE_MOMENT* pMoment) { return (int32_t) pMoment->mvtMtc.bHour; }
int32_t Moment_Minute_Mtc    (const SNEEZE_MOMENT* pMoment) { return (int32_t) pMoment->mvtMtc.bMinute; }
int32_t Moment_Second_Mtc    (const SNEEZE_MOMENT* pMoment) { return (int32_t) pMoment->mvtMtc.bSecond; }
int32_t Moment_Hundredth_Mtc (const SNEEZE_MOMENT* pMoment) { return (int32_t) pMoment->mvtMtc.dwFraction; }

// ---------------------------------------------------------------------------
// Mutators (JS Date set* / setUTC* families, and MTC). Each substitutes one
// field into the cached breakdown of its zone and re-sends the whole set.
// ---------------------------------------------------------------------------

void Moment_Year_Set   (SNEEZE_MOMENT* pMoment, int32_t nYear) { SNEEZE_ABI_CALENDARTIME Calendar = pMoment->cvtLocal; Moment_Calendar_Set (pMoment, kSNEEZE_ABI_CHRONO_ZONE_LOCAL, nYear, Calendar.bMonth, Calendar.bDay, Calendar.bHour, Calendar.bMinute, Calendar.bSecond, (int32_t) Calendar.dwFraction); }
void Moment_Month_Set  (SNEEZE_MOMENT* pMoment, int32_t nMonth) { SNEEZE_ABI_CALENDARTIME Calendar = pMoment->cvtLocal; Moment_Calendar_Set (pMoment, kSNEEZE_ABI_CHRONO_ZONE_LOCAL, Calendar.nYear, nMonth, Calendar.bDay, Calendar.bHour, Calendar.bMinute, Calendar.bSecond, (int32_t) Calendar.dwFraction); }
void Moment_Day_Set    (SNEEZE_MOMENT* pMoment, int32_t nDay) { SNEEZE_ABI_CALENDARTIME Calendar = pMoment->cvtLocal; Moment_Calendar_Set (pMoment, kSNEEZE_ABI_CHRONO_ZONE_LOCAL, Calendar.nYear, Calendar.bMonth, nDay, Calendar.bHour, Calendar.bMinute, Calendar.bSecond, (int32_t) Calendar.dwFraction); }
void Moment_Hour_Set   (SNEEZE_MOMENT* pMoment, int32_t nHour) { SNEEZE_ABI_CALENDARTIME Calendar = pMoment->cvtLocal; Moment_Calendar_Set (pMoment, kSNEEZE_ABI_CHRONO_ZONE_LOCAL, Calendar.nYear, Calendar.bMonth, Calendar.bDay, nHour, Calendar.bMinute, Calendar.bSecond, (int32_t) Calendar.dwFraction); }
void Moment_Minute_Set (SNEEZE_MOMENT* pMoment, int32_t nMinute) { SNEEZE_ABI_CALENDARTIME Calendar = pMoment->cvtLocal; Moment_Calendar_Set (pMoment, kSNEEZE_ABI_CHRONO_ZONE_LOCAL, Calendar.nYear, Calendar.bMonth, Calendar.bDay, Calendar.bHour, nMinute, Calendar.bSecond, (int32_t) Calendar.dwFraction); }
void Moment_Second_Set (SNEEZE_MOMENT* pMoment, int32_t nSecond) { SNEEZE_ABI_CALENDARTIME Calendar = pMoment->cvtLocal; Moment_Calendar_Set (pMoment, kSNEEZE_ABI_CHRONO_ZONE_LOCAL, Calendar.nYear, Calendar.bMonth, Calendar.bDay, Calendar.bHour, Calendar.bMinute, nSecond, (int32_t) Calendar.dwFraction); }
void Moment_Milli_Set  (SNEEZE_MOMENT* pMoment, int32_t nMilli) { SNEEZE_ABI_CALENDARTIME Calendar = pMoment->cvtLocal; Moment_Calendar_Set (pMoment, kSNEEZE_ABI_CHRONO_ZONE_LOCAL, Calendar.nYear, Calendar.bMonth, Calendar.bDay, Calendar.bHour, Calendar.bMinute, Calendar.bSecond, nMilli * HNS_PER_MS); }
void Moment_Tick_Set   (SNEEZE_MOMENT* pMoment, int32_t nTick) { SNEEZE_ABI_CALENDARTIME Calendar = pMoment->cvtLocal; Moment_Calendar_Set (pMoment, kSNEEZE_ABI_CHRONO_ZONE_LOCAL, Calendar.nYear, Calendar.bMonth, Calendar.bDay, Calendar.bHour, Calendar.bMinute, Calendar.bSecond, nTick * HNS_PER_TICK); }

void Moment_Year_Utc_Set   (SNEEZE_MOMENT* pMoment, int32_t nYear) { SNEEZE_ABI_CALENDARTIME Calendar = pMoment->cvtUtc; Moment_Calendar_Set (pMoment, kSNEEZE_ABI_CHRONO_ZONE_UTC, nYear, Calendar.bMonth, Calendar.bDay, Calendar.bHour, Calendar.bMinute, Calendar.bSecond, (int32_t) Calendar.dwFraction); }
void Moment_Month_Utc_Set  (SNEEZE_MOMENT* pMoment, int32_t nMonth) { SNEEZE_ABI_CALENDARTIME Calendar = pMoment->cvtUtc; Moment_Calendar_Set (pMoment, kSNEEZE_ABI_CHRONO_ZONE_UTC, Calendar.nYear, nMonth, Calendar.bDay, Calendar.bHour, Calendar.bMinute, Calendar.bSecond, (int32_t) Calendar.dwFraction); }
void Moment_Day_Utc_Set    (SNEEZE_MOMENT* pMoment, int32_t nDay) { SNEEZE_ABI_CALENDARTIME Calendar = pMoment->cvtUtc; Moment_Calendar_Set (pMoment, kSNEEZE_ABI_CHRONO_ZONE_UTC, Calendar.nYear, Calendar.bMonth, nDay, Calendar.bHour, Calendar.bMinute, Calendar.bSecond, (int32_t) Calendar.dwFraction); }
void Moment_Hour_Utc_Set   (SNEEZE_MOMENT* pMoment, int32_t nHour) { SNEEZE_ABI_CALENDARTIME Calendar = pMoment->cvtUtc; Moment_Calendar_Set (pMoment, kSNEEZE_ABI_CHRONO_ZONE_UTC, Calendar.nYear, Calendar.bMonth, Calendar.bDay, nHour, Calendar.bMinute, Calendar.bSecond, (int32_t) Calendar.dwFraction); }
void Moment_Minute_Utc_Set (SNEEZE_MOMENT* pMoment, int32_t nMinute) { SNEEZE_ABI_CALENDARTIME Calendar = pMoment->cvtUtc; Moment_Calendar_Set (pMoment, kSNEEZE_ABI_CHRONO_ZONE_UTC, Calendar.nYear, Calendar.bMonth, Calendar.bDay, Calendar.bHour, nMinute, Calendar.bSecond, (int32_t) Calendar.dwFraction); }
void Moment_Second_Utc_Set (SNEEZE_MOMENT* pMoment, int32_t nSecond) { SNEEZE_ABI_CALENDARTIME Calendar = pMoment->cvtUtc; Moment_Calendar_Set (pMoment, kSNEEZE_ABI_CHRONO_ZONE_UTC, Calendar.nYear, Calendar.bMonth, Calendar.bDay, Calendar.bHour, Calendar.bMinute, nSecond, (int32_t) Calendar.dwFraction); }
void Moment_Milli_Utc_Set  (SNEEZE_MOMENT* pMoment, int32_t nMilli) { SNEEZE_ABI_CALENDARTIME Calendar = pMoment->cvtUtc; Moment_Calendar_Set (pMoment, kSNEEZE_ABI_CHRONO_ZONE_UTC, Calendar.nYear, Calendar.bMonth, Calendar.bDay, Calendar.bHour, Calendar.bMinute, Calendar.bSecond, nMilli * HNS_PER_MS); }
void Moment_Tick_Utc_Set   (SNEEZE_MOMENT* pMoment, int32_t nTick) { SNEEZE_ABI_CALENDARTIME Calendar = pMoment->cvtUtc; Moment_Calendar_Set (pMoment, kSNEEZE_ABI_CHRONO_ZONE_UTC, Calendar.nYear, Calendar.bMonth, Calendar.bDay, Calendar.bHour, Calendar.bMinute, Calendar.bSecond, nTick * HNS_PER_TICK); }

void Moment_Year_Mtc_Set      (SNEEZE_MOMENT* pMoment, int32_t nYear) { SNEEZE_ABI_CALENDARTIME Calendar = pMoment->mvtMtc; Moment_Calendar_Set (pMoment, kSNEEZE_ABI_CHRONO_ZONE_MTC, nYear, Calendar.bMonth, Calendar.bDay, Calendar.bHour, Calendar.bMinute, Calendar.bSecond, (int32_t) Calendar.dwFraction); }
void Moment_Month_Mtc_Set     (SNEEZE_MOMENT* pMoment, int32_t nMonth) { SNEEZE_ABI_CALENDARTIME Calendar = pMoment->mvtMtc; Moment_Calendar_Set (pMoment, kSNEEZE_ABI_CHRONO_ZONE_MTC, Calendar.nYear, nMonth, Calendar.bDay, Calendar.bHour, Calendar.bMinute, Calendar.bSecond, (int32_t) Calendar.dwFraction); }
void Moment_Day_Mtc_Set       (SNEEZE_MOMENT* pMoment, int32_t nDay) { SNEEZE_ABI_CALENDARTIME Calendar = pMoment->mvtMtc; Moment_Calendar_Set (pMoment, kSNEEZE_ABI_CHRONO_ZONE_MTC, Calendar.nYear, Calendar.bMonth, nDay, Calendar.bHour, Calendar.bMinute, Calendar.bSecond, (int32_t) Calendar.dwFraction); }
void Moment_Hour_Mtc_Set      (SNEEZE_MOMENT* pMoment, int32_t nHour) { SNEEZE_ABI_CALENDARTIME Calendar = pMoment->mvtMtc; Moment_Calendar_Set (pMoment, kSNEEZE_ABI_CHRONO_ZONE_MTC, Calendar.nYear, Calendar.bMonth, Calendar.bDay, nHour, Calendar.bMinute, Calendar.bSecond, (int32_t) Calendar.dwFraction); }
void Moment_Minute_Mtc_Set    (SNEEZE_MOMENT* pMoment, int32_t nMinute) { SNEEZE_ABI_CALENDARTIME Calendar = pMoment->mvtMtc; Moment_Calendar_Set (pMoment, kSNEEZE_ABI_CHRONO_ZONE_MTC, Calendar.nYear, Calendar.bMonth, Calendar.bDay, Calendar.bHour, nMinute, Calendar.bSecond, (int32_t) Calendar.dwFraction); }
void Moment_Second_Mtc_Set    (SNEEZE_MOMENT* pMoment, int32_t nSecond) { SNEEZE_ABI_CALENDARTIME Calendar = pMoment->mvtMtc; Moment_Calendar_Set (pMoment, kSNEEZE_ABI_CHRONO_ZONE_MTC, Calendar.nYear, Calendar.bMonth, Calendar.bDay, Calendar.bHour, Calendar.bMinute, nSecond, (int32_t) Calendar.dwFraction); }
void Moment_Hundredth_Mtc_Set (SNEEZE_MOMENT* pMoment, int32_t nHundredth) { SNEEZE_ABI_CALENDARTIME Calendar = pMoment->mvtMtc; Moment_Calendar_Set (pMoment, kSNEEZE_ABI_CHRONO_ZONE_MTC, Calendar.nYear, Calendar.bMonth, Calendar.bDay, Calendar.bHour, Calendar.bMinute, Calendar.bSecond, nHundredth); }

void Moment_Ut_Set (SNEEZE_MOMENT* pMoment, int64_t ut) { Moment_Scale_Set (pMoment, kSNEEZE_ABI_CHRONO_SCALE_UT, ut); }
void Moment_Wt_Set (SNEEZE_MOMENT* pMoment, int64_t wt) { Moment_Scale_Set (pMoment, kSNEEZE_ABI_CHRONO_SCALE_WT, wt); }
void Moment_Tt_Set (SNEEZE_MOMENT* pMoment, int64_t tt) { Moment_Scale_Set (pMoment, kSNEEZE_ABI_CHRONO_SCALE_TT, tt); }
void Moment_Mt_Set (SNEEZE_MOMENT* pMoment, int64_t mt) { Moment_Scale_Set (pMoment, kSNEEZE_ABI_CHRONO_SCALE_MT, mt); }

// ---------------------------------------------------------------------------
// Formatting.
// ---------------------------------------------------------------------------

char* Moment_String_Iso (const SNEEZE_MOMENT* pMoment)
{
   char     aText[40];
   uint32_t nMs    = pMoment->cvtUtc.dwFraction / HNS_PER_MS;
   int      nCount = snprintf (aText, sizeof (aText), "%04d-%02d-%02dT%02d:%02d:%02d.%03uZ", (int) pMoment->cvtUtc.nYear, (int) pMoment->cvtUtc.bMonth, (int) pMoment->cvtUtc.bDay, (int) pMoment->cvtUtc.bHour, (int) pMoment->cvtUtc.bMinute, (int) pMoment->cvtUtc.bSecond, nMs);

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

char* Moment_String     (const SNEEZE_MOMENT* pMoment) { return Moment_Format (pMoment, kSNEEZE_ABI_CHRONO_ZONE_LOCAL, ""); }
char* Moment_String_Utc (const SNEEZE_MOMENT* pMoment) { return Moment_Format (pMoment, kSNEEZE_ABI_CHRONO_ZONE_UTC,   ""); }
char* Moment_String_Mtc (const SNEEZE_MOMENT* pMoment) { return Moment_Format (pMoment, kSNEEZE_ABI_CHRONO_ZONE_MTC,   ""); }
