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

// SNEEZE_ABI_MAPOBJECT - the 528-byte map-object wire struct and its builder.
// Fill one in guest memory, then hand its HMAPOBJECT handle to Fabric_Node_Root /
// Fabric_Node_Open, which pass its (offset, length) to the host. The layout is
// the C struct in sneeze_abi.h. Mirrors sdk/rust/src/mapobject.rs.

#include <stdlib.h>
#include <string.h>

#include "sneeze.h"

// A static assert guarding the wire size, the C twin of the Rust const assert.
typedef char SNEEZE_ASSERT_MAPOBJECT_SIZE[(sizeof (SNEEZE_ABI_MAPOBJECT) == SNEEZE_ABI_MAPOBJECT_SIZE) ? 1 : -1];

// HMAPOBJECT is the builder pointer as a wasm32 offset; resolve it back here.
static PSNEEZE_ABI_MAPOBJECT MapObject_Pointer (HMAPOBJECT pObject)
{
   PSNEEZE_ABI_MAPOBJECT pResult = NULL;

   if (pObject != 0)
   {
      pResult = (PSNEEZE_ABI_MAPOBJECT) (uintptr_t) pObject;
   }

   return pResult;
}

// dwColor packs into fColor's bits (the engine reads the bits as the color).
static float MapObject_Color (uint32_t dwColor)
{
   float fColor;

   memcpy (&fColor, &dwColor, 4);

   return fColor;
}

// --- Construction: one factory per class. Self starts as SNEEZE_OBJECTIX_IDENTITY
//     ("assign me the next free index"); override with MapObject_ObjectIx. ---

HMAPOBJECT MapObject_New (uint16_t wClass)
{
   HMAPOBJECT           pObject   = 0;
   PSNEEZE_ABI_MAPOBJECT pMapObject = (PSNEEZE_ABI_MAPOBJECT) malloc (sizeof (SNEEZE_ABI_MAPOBJECT));

   if (pMapObject != NULL)
   {
      memset (pMapObject, 0, sizeof (SNEEZE_ABI_MAPOBJECT));

      pMapObject->qwComposed_Self = SNEEZE_OBJECTIX_COMPOSE (wClass, SNEEZE_OBJECTIX_IDENTITY);

      pMapObject->d3Scale[0] = 1.0;
      pMapObject->d3Scale[1] = 1.0;
      pMapObject->d3Scale[2] = 1.0;

      pMapObject->d4Rotation[0] = 0.0;
      pMapObject->d4Rotation[1] = 0.0;
      pMapObject->d4Rotation[2] = 0.0;
      pMapObject->d4Rotation[3] = 1.0;

      pObject = (HMAPOBJECT) (uintptr_t) pMapObject;
   }

   return pObject;
}

HMAPOBJECT MapObject_Root        (void) { return MapObject_New (kSNEEZE_ABI_MAP_OBJECT_CLASS_ROOT); }
HMAPOBJECT MapObject_Celestial   (void) { return MapObject_New (kSNEEZE_ABI_MAP_OBJECT_CLASS_CELESTIAL); }
HMAPOBJECT MapObject_Terrestrial (void) { return MapObject_New (kSNEEZE_ABI_MAP_OBJECT_CLASS_TERRESTRIAL); }
HMAPOBJECT MapObject_Physical    (void) { return MapObject_New (kSNEEZE_ABI_MAP_OBJECT_CLASS_PHYSICAL); }
HMAPOBJECT MapObject_Panel       (void) { return MapObject_New (kSNEEZE_ABI_MAP_OBJECT_CLASS_PANEL); }
HMAPOBJECT MapObject_Light       (void) { return MapObject_New (kSNEEZE_ABI_MAP_OBJECT_CLASS_LIGHT); }

void MapObject_Free (HMAPOBJECT pObject)
{
   if (pObject != 0)
   {
      free (MapObject_Pointer (pObject));
   }
}

// --- Identity ---

void MapObject_Parent (HMAPOBJECT pObject, uint16_t wClass, uint64_t twObjectIx)
{
   PSNEEZE_ABI_MAPOBJECT pMapObject = MapObject_Pointer (pObject);

   if (pMapObject != NULL)
   {
      pMapObject->qwComposed_Parent = SNEEZE_OBJECTIX_COMPOSE (wClass, twObjectIx);
   }
}

void MapObject_ObjectIx (HMAPOBJECT pObject, uint64_t twObjectIx)
{
   PSNEEZE_ABI_MAPOBJECT pMapObject = MapObject_Pointer (pObject);

   if (pMapObject != NULL)
   {
      uint16_t wClass = SNEEZE_OBJECTIX_CLASS (pMapObject->qwComposed_Self);

      pMapObject->qwComposed_Self = SNEEZE_OBJECTIX_COMPOSE (wClass, twObjectIx);
   }
}

// --- Name / resource (UTF-16 name; UTF-8 reference URL) ---

void MapObject_Name (HMAPOBJECT pObject, const char* sName)
{
   PSNEEZE_ABI_MAPOBJECT pMapObject = MapObject_Pointer (pObject);

   if (pMapObject != NULL)
   {
      const char* sSafe = (sName != NULL) ? sName : "";
      int32_t     nIz   = 0;

      memset (pMapObject->wsName, 0, sizeof (pMapObject->wsName));

      while ((sSafe[nIz] != '\0')  &&  (nIz < 48))
      {
         pMapObject->wsName[nIz] = (uint16_t) (uint8_t) sSafe[nIz];
         nIz++;
      }
   }
}

void MapObject_Reference (HMAPOBJECT pObject, const char* sReference)
{
   PSNEEZE_ABI_MAPOBJECT pMapObject = MapObject_Pointer (pObject);

   if (pMapObject != NULL)
   {
      const char* sSafe   = (sReference != NULL) ? sReference : "";
      size_t      nLength = strlen (sSafe);

      if (nLength > 127)
      {
         nLength = 127;
      }

      memset (pMapObject->sReference, 0, sizeof (pMapObject->sReference));
      memcpy (pMapObject->sReference, sSafe, nLength);
   }
}

// --- Type ---

void MapObject_Type (HMAPOBJECT pObject, uint8_t bType)
{
   PSNEEZE_ABI_MAPOBJECT pMapObject = MapObject_Pointer (pObject);

   if (pMapObject != NULL)
   {
      pMapObject->bType = bType;
   }
}

void MapObject_Subtype (HMAPOBJECT pObject, uint8_t bSubtype)
{
   PSNEEZE_ABI_MAPOBJECT pMapObject = MapObject_Pointer (pObject);

   if (pMapObject != NULL)
   {
      pMapObject->bSubtype = bSubtype;
   }
}

// --- Transform ---

void MapObject_Position (HMAPOBJECT pObject, double dX, double dY, double dZ)
{
   PSNEEZE_ABI_MAPOBJECT pMapObject = MapObject_Pointer (pObject);

   if (pMapObject != NULL)
   {
      pMapObject->d3Position[0] = dX;
      pMapObject->d3Position[1] = dY;
      pMapObject->d3Position[2] = dZ;
   }
}

void MapObject_Rotation (HMAPOBJECT pObject, double dX, double dY, double dZ, double dW)
{
   PSNEEZE_ABI_MAPOBJECT pMapObject = MapObject_Pointer (pObject);

   if (pMapObject != NULL)
   {
      pMapObject->d4Rotation[0] = dX;
      pMapObject->d4Rotation[1] = dY;
      pMapObject->d4Rotation[2] = dZ;
      pMapObject->d4Rotation[3] = dW;
   }
}

void MapObject_Scale (HMAPOBJECT pObject, double dScale)
{
   PSNEEZE_ABI_MAPOBJECT pMapObject = MapObject_Pointer (pObject);

   if (pMapObject != NULL)
   {
      pMapObject->d3Scale[0] = dScale;
      pMapObject->d3Scale[1] = dScale;
      pMapObject->d3Scale[2] = dScale;
   }
}

void MapObject_Scale_Axes (HMAPOBJECT pObject, double dX, double dY, double dZ)
{
   PSNEEZE_ABI_MAPOBJECT pMapObject = MapObject_Pointer (pObject);

   if (pMapObject != NULL)
   {
      pMapObject->d3Scale[0] = dX;
      pMapObject->d3Scale[1] = dY;
      pMapObject->d3Scale[2] = dZ;
   }
}

void MapObject_Bound (HMAPOBJECT pObject, double dX, double dY, double dZ)
{
   PSNEEZE_ABI_MAPOBJECT pMapObject = MapObject_Pointer (pObject);

   if (pMapObject != NULL)
   {
      pMapObject->d3Max[0] = dX;
      pMapObject->d3Max[1] = dY;
      pMapObject->d3Max[2] = dZ;
   }
}

// --- Orbit ---

void MapObject_Orbit (HMAPOBJECT pObject, double dA, double dB, int64_t dttxPeriod, int64_t dttxOrigin)
{
   PSNEEZE_ABI_MAPOBJECT pMapObject = MapObject_Pointer (pObject);

   if (pMapObject != NULL)
   {
      pMapObject->dA         = dA;
      pMapObject->dB         = dB;
      pMapObject->dttxPeriod = dttxPeriod;
      pMapObject->dttxOrigin = dttxOrigin;
   }
}

// --- Properties (set as a unit, one call per class) ---

void MapObject_Properties_Celestial (HMAPOBJECT pObject, float fMass, float fGravity, uint32_t dwColor, float fBrightness, float fReflectivity)
{
   PSNEEZE_ABI_MAPOBJECT pMapObject = MapObject_Pointer (pObject);

   if (pMapObject != NULL)
   {
      pMapObject->fMass         = fMass;
      pMapObject->fGravity      = fGravity;
      pMapObject->fColor        = MapObject_Color (dwColor);
      pMapObject->fBrightness   = fBrightness;
      pMapObject->fReflectivity = fReflectivity;
   }
}

// A light overlays the celestial region: fOpeningAngle/fFalloffAngle occupy the
// fMass/fGravity bytes (degrees; spot only), sharing fColor/fBrightness.
void MapObject_Properties_Light (HMAPOBJECT pObject, float fOpeningAngle, float fFalloffAngle, uint32_t dwColor, float fBrightness)
{
   PSNEEZE_ABI_MAPOBJECT pMapObject = MapObject_Pointer (pObject);

   if (pMapObject != NULL)
   {
      pMapObject->fMass       = fOpeningAngle;
      pMapObject->fGravity    = fFalloffAngle;
      pMapObject->fColor      = MapObject_Color (dwColor);
      pMapObject->fBrightness = fBrightness;
   }
}
