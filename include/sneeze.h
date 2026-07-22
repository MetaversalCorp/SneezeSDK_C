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

// ===========================================================================
// sneeze.h - the guest-side C SDK for Sneeze WASM modules.
//
// This is the ergonomic C binding that layers on top of the canonical ABI
// (sneeze_abi.h). A module talks to the engine through exactly one host import
// (Sneeze.Call) and a handful of exports; this SDK hides that behind a flat set
// of typed functions, mirroring the Rust SDK (see sdk/rust) function for
// function.
//
// The object model is rooted at a fabric. The engine hands your Instance_Open
// an HFABRIC; from it you reach the singleton subsystems (Console_*, Storage_*,
// Data_*, Scene_*) and the immutable Open snapshot (Location_*, Resource_*,
// Container_*, Signature_*, Agent_*, Services/Modules). Nodes are many per
// fabric, so an HNODE carries its own composed index and is mutated by it.
// Builders are HMAPOBJECT handles filled with MapObject_* then handed to Scene_*.
//
// You implement the lifecycle by defining any of Instance_Init / Instance_Open /
// Instance_Close / Instance_Shutdown; the SDK emits the seven raw ABI exports
// for you and routes them here. Example:
//
//       #include "sneeze.h"
//
//       void Instance_Open (HFABRIC twFabricIx)
//       {
//          Console_Log (twFabricIx, "hello from wasm");
//
//          HMAPOBJECT pObject = MapObject_Physical ();
//          MapObject_Name      (pObject, "Stool");
//          MapObject_Reference (pObject, "assets/Stool.glb");
//          Scene_Node_Root (twFabricIx, pObject);
//          MapObject_Free (pObject);
//       }
//
// The ABI contract is sdk/include/sneeze_abi.h; this SDK mirrors it.
// ===========================================================================

#ifndef SNEEZE_H
#define SNEEZE_H

#include <stdint.h>
#include <stdbool.h>

#include "sneeze_abi.h"

#ifdef __cplusplus
extern "C" {
#endif

// ---------------------------------------------------------------------------
// INSTANCE - the lifecycle a guest module implements. Define any subset; each
// has a do-nothing weak default in the SDK, so you override only what you use.
// The SDK's own exports (Alloc/Free/Notify/Init/Open/Close/Shutdown) call
// these. Because one WASM instance can serve several fabrics at once, key any
// per-fabric state you retain by the HFABRIC value.
// ---------------------------------------------------------------------------

void Instance_Init     (void);                       // module loaded, before any fabric
void Instance_Open     (HFABRIC twFabricIx);         // a fabric opened
void Instance_Close    (HFABRIC twFabricIx);         // a fabric closed
void Instance_Shutdown (void);                       // module unloading

// ---------------------------------------------------------------------------
// CONSOLE - developer console, forwarded to the container's log stream.
// ---------------------------------------------------------------------------

void Console_Log             (HFABRIC twFabricIx, const char* sText);
void Console_Debug           (HFABRIC twFabricIx, const char* sText);
void Console_Info            (HFABRIC twFabricIx, const char* sText);
void Console_Warn            (HFABRIC twFabricIx, const char* sText);
void Console_Error           (HFABRIC twFabricIx, const char* sText);
void Console_Group           (HFABRIC twFabricIx, const char* sText);
void Console_Group_Collapsed (HFABRIC twFabricIx, const char* sText);
void Console_Count           (HFABRIC twFabricIx, const char* sText);
void Console_Count_Reset     (HFABRIC twFabricIx, const char* sText);
void Console_Time            (HFABRIC twFabricIx, const char* sText);
void Console_Time_End        (HFABRIC twFabricIx, const char* sText);
void Console_Time_Log        (HFABRIC twFabricIx, const char* sText);
void Console_Assert          (HFABRIC twFabricIx, bool bCondition, const char* sText);
void Console_Group_End       (HFABRIC twFabricIx);

// ---------------------------------------------------------------------------
// STORAGE - persistent JSON document store, per scope. Values are JSON text in
// both directions. An empty path ("") addresses the scope's whole root document.
// Storage_Get returns a malloc'd, NUL-terminated string the caller frees with
// free(), or NULL for a missing/null value.
// ---------------------------------------------------------------------------

bool  Storage_Has    (HFABRIC twFabricIx, enum eSNEEZE_ABI_SILO_SCOPE eScope, const char* sPath);
char* Storage_Get    (HFABRIC twFabricIx, enum eSNEEZE_ABI_SILO_SCOPE eScope, const char* sPath);
bool  Storage_Set    (HFABRIC twFabricIx, enum eSNEEZE_ABI_SILO_SCOPE eScope, const char* sPath, const char* sJson);
bool  Storage_Remove (HFABRIC twFabricIx, enum eSNEEZE_ABI_SILO_SCOPE eScope, const char* sPath);

// ---------------------------------------------------------------------------
// DATA - the fabric's read-only config "Data" tree. Values are JSON text; an
// empty path ("") addresses the whole document. The immutable analog of storage:
// Has and Get only, no scope. Data_Get returns a malloc'd, NUL-terminated string
// the caller frees with free(), or NULL for a missing/null value.
// ---------------------------------------------------------------------------

bool  Data_Has (HFABRIC twFabricIx, const char* sPath);
char* Data_Get (HFABRIC twFabricIx, const char* sPath);

// ---------------------------------------------------------------------------
// MAPOBJECT builder - fill one in guest memory, then hand it to Scene_Node_Root
// or Scene_Node_Open. HMAPOBJECT is an opaque handle to a guest-local builder.
// MapObject_New / class factories allocate one (self starts as
// SNEEZE_OBJECTIX_IDENTITY); MapObject_Free releases it.
// ---------------------------------------------------------------------------

HMAPOBJECT MapObject_New         (uint16_t wClass);
HMAPOBJECT MapObject_Root        (void);
HMAPOBJECT MapObject_Celestial   (void);
HMAPOBJECT MapObject_Terrestrial (void);
HMAPOBJECT MapObject_Physical    (void);
HMAPOBJECT MapObject_Panel       (void);
HMAPOBJECT MapObject_Light       (void);
void       MapObject_Free        (HMAPOBJECT pObject);

void MapObject_Parent     (HMAPOBJECT pObject, uint16_t wClass, uint64_t twObjectIx);
void MapObject_ObjectIx   (HMAPOBJECT pObject, uint64_t twObjectIx);
void MapObject_Name       (HMAPOBJECT pObject, const char* sName);
void MapObject_Reference  (HMAPOBJECT pObject, const char* sReference);
void MapObject_Type       (HMAPOBJECT pObject, uint8_t bType);
void MapObject_Subtype    (HMAPOBJECT pObject, uint8_t bSubtype);
void MapObject_Position   (HMAPOBJECT pObject, double dX, double dY, double dZ);
void MapObject_Rotation   (HMAPOBJECT pObject, double dX, double dY, double dZ, double dW);
void MapObject_Scale      (HMAPOBJECT pObject, double dScale);
void MapObject_Scale_Axes (HMAPOBJECT pObject, double dX, double dY, double dZ);
void MapObject_Bound      (HMAPOBJECT pObject, double dX, double dY, double dZ);
void MapObject_Orbit      (HMAPOBJECT pObject, double dA, double dB, int64_t tmPeriod, int64_t tmOrigin);

// dwColor is 0xRRGGBB, packed into fColor's bits (the engine reads the bits).
void MapObject_Properties_Celestial (HMAPOBJECT pObject, float fMass, float fGravity, uint32_t dwColor, float fBrightness, float fReflectivity);
void MapObject_Properties_Light     (HMAPOBJECT pObject, float fOpeningAngle, float fFalloffAngle, uint32_t dwColor, float fBrightness);

// ---------------------------------------------------------------------------
// SCENE - node-tree construction on the fabric's container. Node_Root/Node_Map
// take the fabric; Node_Open reads the parent from the map object's own parent
// index and Node_Close takes only the node, so both ignore twFabricIx (kept for
// call-site symmetry with the rest of the fabric-rooted API).
// ---------------------------------------------------------------------------

HNODE Scene_Node_Root  (HFABRIC twFabricIx, HMAPOBJECT pObject);
HNODE Scene_Node_Map   (HFABRIC twFabricIx, const char* sPath);
HNODE Scene_Node_Open  (HFABRIC twFabricIx, HMAPOBJECT pObject);
bool  Scene_Node_Close (HFABRIC twFabricIx, HNODE qwComposed);

// ---------------------------------------------------------------------------
// NODE - a live scene object, mutated by its composed index (HNODE).
// ---------------------------------------------------------------------------

void Node_Position   (HNODE qwComposed, double dX, double dY, double dZ);
void Node_Scale      (HNODE qwComposed, double dScale);
void Node_Scale_Axes (HNODE qwComposed, double dX, double dY, double dZ);
void Node_Bound      (HNODE qwComposed, double dX, double dY, double dZ);
void Node_Name       (HNODE qwComposed, const char* sName);
void Node_Resource   (HNODE qwComposed, const char* sUrl);
void Node_Panel      (HNODE qwComposed, const char* sRml);

uint16_t Node_Class    (HNODE qwComposed);
uint64_t Node_ObjectIx (HNODE qwComposed);
bool     Node_IsValid  (HNODE qwComposed);          // false only if the creating call failed

// ---------------------------------------------------------------------------
// Snapshot views - the immutable Open snapshot, parsed once (privately) before
// Instance_Open runs. Every getter returns a stable pointer valid until the next
// Open; a missing field yields an empty string (never NULL). All take HFABRIC
// for call-site symmetry; the SDK currently holds one global snapshot (the
// most-recently-opened fabric), mirroring the Rust SDK.
// ---------------------------------------------------------------------------

// LOCATION - the launching resource's reference URL, split into parts.
const char* Location_Href     (HFABRIC twFabricIx);
const char* Location_Protocol (HFABRIC twFabricIx);
const char* Location_Host     (HFABRIC twFabricIx);
const char* Location_Pathname (HFABRIC twFabricIx);
const char* Location_Origin   (HFABRIC twFabricIx);

// RESOURCE - the launching resource's identity.
uint64_t    Resource_Id   (HFABRIC twFabricIx);
const char* Resource_Name (HFABRIC twFabricIx);

// CONTAINER - container identity and trust (Trust is an eSNEEZE_ABI_TRUST value).
const char* Container_Name                (HFABRIC twFabricIx);
const char* Container_Organization        (HFABRIC twFabricIx);
const char* Container_OrganizationHash    (HFABRIC twFabricIx);
const char* Container_Persona             (HFABRIC twFabricIx);
const char* Container_PersonaHash         (HFABRIC twFabricIx);
const char* Container_Fingerprint         (HFABRIC twFabricIx);
int32_t     Container_Trust               (HFABRIC twFabricIx);
const char* Container_DisplayName         (HFABRIC twFabricIx);
const char* Container_DisplayOrganization (HFABRIC twFabricIx);

// SIGNATURE - the MSF verification result.
const char* Signature_Algorithm      (HFABRIC twFabricIx);
bool        Signature_IsValid        (HFABRIC twFabricIx);
bool        Signature_IsChainTrusted (HFABRIC twFabricIx);
bool        Signature_IsChainExpired (HFABRIC twFabricIx);

// AGENT - host-supplied identity (a navigator analog).
const char* Agent_Browser_Name    (HFABRIC twFabricIx);
const char* Agent_Browser_Version (HFABRIC twFabricIx);
const char* Agent_Engine_Name     (HFABRIC twFabricIx);
const char* Agent_Engine_Version  (HFABRIC twFabricIx);
const char* Agent_Platform        (HFABRIC twFabricIx);
const char* Agent_Language        (HFABRIC twFabricIx);

// SERVICE - declared services (a name/type/endpoint plus the module names used).
int32_t     Services_Count        (HFABRIC twFabricIx);
const char* Service_Name          (HFABRIC twFabricIx, int32_t nIz);
const char* Service_Type          (HFABRIC twFabricIx, int32_t nIz);
const char* Service_Endpoint      (HFABRIC twFabricIx, int32_t nIz);
int32_t     Service_Modules_Count (HFABRIC twFabricIx, int32_t nIz);
const char* Service_Module        (HFABRIC twFabricIx, int32_t nIzService, int32_t nIzModule);

// MODULE - declared WASM modules (url + SRI hash).
int32_t     Modules_Count (HFABRIC twFabricIx);
const char* Module_Url    (HFABRIC twFabricIx, int32_t nIz);
const char* Module_Hash   (HFABRIC twFabricIx, int32_t nIz);

#ifdef __cplusplus
} // extern "C"
#endif

#endif // SNEEZE_H
