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
// The object model is rooted at a HOST. The engine hands your Instance_Open a
// HOST* (persistent for that fabric's lifetime, allocated at Open and freed at
// Close); from it you reach the singleton subsystems (Console_*, Storage_*,
// Data_*, Services_*, Network_*) and the node-tree API (Fabric_*), plus the
// immutable Open snapshot (Location_*, Resource_*, Container_*, Signature_*,
// Agent_*, Modules). Nodes are many per fabric, so an HNODE carries its own
// composed index and is mutated by it; a request is likewise many per fabric, so
// an HREQUEST carries its own handle and is read through Request_*. Builders are
// HMAPOBJECT handles filled with MapObject_* then handed to Fabric_Node_Root /
// Fabric_Node_Open.
//
// You implement the lifecycle by defining any of Instance_Init / Instance_Open /
// Instance_Close / Instance_Shutdown; the SDK emits the seven raw ABI exports
// for you and routes them here. Example:
//
//       #include "sneeze.h"
//
//       void Instance_Open (HOST* pHost)
//       {
//          Console_Log (pHost, "hello from wasm");
//
//          HMAPOBJECT pObject = MapObject_Physical ();
//          MapObject_Name      (pObject, "Stool");
//          MapObject_Reference (pObject, "assets/Stool.glb");
//          Fabric_Node_Root (pHost, pObject);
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
#include "sneeze_version.h"

#ifdef __cplusplus
extern "C" {
#endif

// ---------------------------------------------------------------------------
// VERSION - this SDK's own release version, from sneeze_version.h. Distinct
// from SNEEZE_ABI_VERSION (sneeze_abi.h), which versions the wire framing and
// moves only on a breaking packet-format change. Use the macros to compile
// against a minimum, and getSDKVersion for a printable string:
//
//    #if SNEEZE_SDK_VERSION_MAJOR >= 1
//    Console_Log (pHost, getSDKVersion ());
//
// The returned pointer is a string literal with static storage - never free
// it. A build may override the version; see sneeze_version.h.
// ---------------------------------------------------------------------------

const char* getSDKVersion (void);

// ---------------------------------------------------------------------------
// HOST - the guest-SDK root handle. It wraps the u64 fabric index the wire
// formats call twFabricIx; the SDK allocates one per fabric at Open, keeps it
// stable across callbacks, and frees it at Close. Every subsystem call takes a
// HOST* so C matches the pHost handle used by the C++ and Rust SDKs. Treat it as
// opaque - do not read twFabricIx directly.
// ---------------------------------------------------------------------------

typedef struct { uint64_t twFabricIx; } HOST;

// ---------------------------------------------------------------------------
// INSTANCE - the lifecycle a guest module implements. Define any subset; each
// has a do-nothing weak default in the SDK, so you override only what you use.
// The SDK's own exports (Alloc/Free/Notify/Init/Open/Close/Shutdown) call
// these. Because one WASM instance can serve several fabrics at once, key any
// per-fabric state you retain by the HOST* value (stable for that fabric).
// ---------------------------------------------------------------------------

void Instance_Init     (void);                       // module loaded, before any fabric
void Instance_Open     (HOST* pHost);                // a fabric opened
void Instance_Close    (HOST* pHost);                // a fabric closed
void Instance_Shutdown (void);                       // module unloading

// A timer armed via Timer_Set / Timer_Interval fired. twTimerIx is the id that
// arming returned; qwParam is the cookie passed when arming. Weak default: ignore.
void Instance_Timer    (HOST* pHost, uint64_t twTimerIx, uint64_t qwParam);

// A request sent via Request_Send finished. bSuccess distinguishes a completed
// exchange from a transport failure - it is NOT the HTTP status, so a 404 arrives
// with bSuccess true and Request_Status == 404. Read the response through
// hRequest, then Request_Close it (the guest owns the handle). Weak default:
// ignore, which leaks the handle, so define it if you send requests.
void Instance_Request  (HOST* pHost, HREQUEST hRequest, bool bSuccess);

// A socket opened via Network_Socket_Open changed state. These are the browser's
// four WebSocket events: onopen, onmessage, onerror, onclose.
// Instance_Socket_Received says a message is waiting and how big it is; take it
// with Socket_Recv or Socket_Recv_Text, or it stays queued. Instance_Socket_Failed
// is always followed by Instance_Socket_Closed with wCode 1006, because a failure
// means no closing handshake happened. Weak defaults: ignore.
void Instance_Socket_Opened   (HOST* pHost, HSOCKET hSocket);
void Instance_Socket_Received (HOST* pHost, HSOCKET hSocket, bool bBinary, int64_t nSize);
void Instance_Socket_Failed   (HOST* pHost, HSOCKET hSocket);
void Instance_Socket_Closed   (HOST* pHost, HSOCKET hSocket, int32_t wCode, bool bClean);

// A Socket.IO connection opened via Network_Io_Open. Instance_Io_Received is
// onAny: take the event name with Io_Recv_Event then the payload with Io_Recv.
// Instance_Io_Acked is the reply to one Io_Emit_*_Ex; qwParam is the cookie from
// that emit, and Io_Recv_Ack takes the payload. Weak defaults: ignore.
void Instance_Io_Opened   (HOST* pHost, HIO hIo);
void Instance_Io_Received (HOST* pHost, HIO hIo, bool bBinary, int64_t nSize);
void Instance_Io_Failed   (HOST* pHost, HIO hIo);
void Instance_Io_Closed   (HOST* pHost, HIO hIo, int32_t wCode, bool bClean);
void Instance_Io_Acked    (HOST* pHost, HIO hIo, uint64_t qwParam, int64_t nSize);

#ifdef TEMPORARY_DIGIT_KEYS
// TEMPORARY: digit key 0..9 pressed in the host viewport. Weak default: ignore.
void Instance_Key (HOST* pHost, int nDigit);
#endif

// ---------------------------------------------------------------------------
// CONSOLE - developer console, forwarded to the container's log stream.
// ---------------------------------------------------------------------------

void Console_Log             (HOST* pHost, const char* sText);
void Console_Debug           (HOST* pHost, const char* sText);
void Console_Info            (HOST* pHost, const char* sText);
void Console_Warn            (HOST* pHost, const char* sText);
void Console_Error           (HOST* pHost, const char* sText);
void Console_Group           (HOST* pHost, const char* sText);
void Console_Group_Collapsed (HOST* pHost, const char* sText);
void Console_Count           (HOST* pHost, const char* sText);
void Console_Count_Reset     (HOST* pHost, const char* sText);
void Console_Time            (HOST* pHost, const char* sText);
void Console_Time_End        (HOST* pHost, const char* sText);
void Console_Time_Log        (HOST* pHost, const char* sText);
void Console_Assert          (HOST* pHost, bool bCondition, const char* sText);
void Console_Group_End       (HOST* pHost);

// ---------------------------------------------------------------------------
// STORAGE - persistent JSON document store, per scope. Values are JSON text in
// both directions. An empty path ("") addresses the scope's whole root document.
// Storage_Get returns a malloc'd, NUL-terminated string the caller frees with
// free(), or NULL for a missing/null value.
// ---------------------------------------------------------------------------

bool  Storage_Has    (HOST* pHost, enum eSNEEZE_ABI_SILO_SCOPE eScope, const char* sPath);
char* Storage_Get    (HOST* pHost, enum eSNEEZE_ABI_SILO_SCOPE eScope, const char* sPath);
bool  Storage_Set    (HOST* pHost, enum eSNEEZE_ABI_SILO_SCOPE eScope, const char* sPath, const char* sJson);
bool  Storage_Remove (HOST* pHost, enum eSNEEZE_ABI_SILO_SCOPE eScope, const char* sPath);

// ---------------------------------------------------------------------------
// DATA - the fabric's read-only config "Data" tree. Values are JSON text; an
// empty path ("") addresses the whole document. The immutable analog of storage:
// Has and Get only, no scope. Data_Get returns a malloc'd, NUL-terminated string
// the caller frees with free(), or NULL for a missing/null value.
// ---------------------------------------------------------------------------

bool  Data_Has (HOST* pHost, const char* sPath);
char* Data_Get (HOST* pHost, const char* sPath);

// ---------------------------------------------------------------------------
// SERVICES - the fabric's declared services, read-only and on-demand, keyed by
// service name (the DATA model, one level by name rather than a dotted path). A
// service object may carry any fields the fabric author chose, so Get returns
// the named service's whole JSON object as text (malloc'd, NUL-terminated, the
// caller frees with free(), or NULL for an absent service) for the module to
// parse itself.
// ---------------------------------------------------------------------------

bool  Services_Has (HOST* pHost, const char* sName);
char* Services_Get (HOST* pHost, const char* sName);

// ---------------------------------------------------------------------------
// MAPOBJECT builder - fill one in guest memory, then hand it to Fabric_Node_Root
// or Fabric_Node_Open. HMAPOBJECT is an opaque handle to a guest-local builder.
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
// SCENE (reserved)
// ---------------------------------------------------------------------------

/*
bool Scene_Ambient_Get     (HOST* pHost, ...);
bool Scene_Ambient_Set     (HOST* pHost, ...);
bool Scene_Directional_Get (HOST* pHost, ...);
bool Scene_Directional_Set (HOST* pHost, ...);
bool Scene_Background_Get  (HOST* pHost, ...);
bool Scene_Background_Set  (HOST* pHost, ...);
*/

// ---------------------------------------------------------------------------
// FABRIC - node-tree construction on the fabric's container. The first two hand
// the fabric to a browser-assigned map service (after which the module no longer
// mutates its nodes directly); the rest are the guest-assigned node-tree calls.
// Node_Root/Node_Map_Data take the host; Node_Open reads the parent from the map
// object's own parent index and Node_Close takes only the node, so both ignore
// pHost (kept for call-site symmetry with the rest of the fabric-rooted API).
// Method order matches sneeze_abi.h.
// ---------------------------------------------------------------------------

// Connect a map service. SNEEZE_MAP_SERVICE is the raw ABI struct, filled by the
// caller (from its own knowledge, or from Services_Get(name) which it parses).
// Fabric_Node_Map_Service takes that struct; Fabric_Node_Map_Service_Ex names a
// service the host reads from the fabric's Services[name] and fills the struct
// itself. Both return true if the host accepted the connection request.
typedef SNEEZE_ABI_MAP_SERVICE SNEEZE_MAP_SERVICE;

bool  Fabric_Node_Map_Service    (HOST* pHost, const SNEEZE_MAP_SERVICE* pService);
bool  Fabric_Node_Map_Service_Ex (HOST* pHost, const char* sName);
HNODE Fabric_Node_Map_Data       (HOST* pHost, const char* sPath);
HNODE Fabric_Node_Root           (HOST* pHost, HMAPOBJECT pObject);
HNODE Fabric_Node_Open           (HOST* pHost, HMAPOBJECT pObject);
bool  Fabric_Node_Close          (HOST* pHost, HNODE qwComposed);

// ---------------------------------------------------------------------------
// NODE - a live scene object, mutated by its composed index (HNODE).
// The _Set names are the current setters. The unsuffixed names call the same
// ABI method numbers, so a module already built against them keeps working,
// and those names are scheduled for removal.
// ---------------------------------------------------------------------------

#if defined (_MSC_VER)
#define SNEEZE_DEPRECATED(sMessage) __declspec (deprecated (sMessage))
#elif defined (__GNUC__) || defined (__clang__)
#define SNEEZE_DEPRECATED(sMessage) __attribute__ ((deprecated (sMessage)))
#else
#define SNEEZE_DEPRECATED(sMessage)
#endif

void Node_Position_Set   (HNODE qwComposed, double dX, double dY, double dZ);
void Node_Rotation_Set   (HNODE qwComposed, double dX, double dY, double dZ, double dW);
void Node_Scale_Set      (HNODE qwComposed, double dScale);
void Node_Scale_Axes_Set (HNODE qwComposed, double dX, double dY, double dZ);
void Node_Bound_Set      (HNODE qwComposed, double dX, double dY, double dZ);
void Node_Name_Set       (HNODE qwComposed, const char* sName);
void Node_Resource_Set   (HNODE qwComposed, const char* sUrl);
void Node_Panel_Set      (HNODE qwComposed, const char* sRml);

SNEEZE_DEPRECATED ("scheduled for removal; use Node_Position_Set")
void Node_Position   (HNODE qwComposed, double dX, double dY, double dZ);
SNEEZE_DEPRECATED ("scheduled for removal; use Node_Rotation_Set")
void Node_Rotation   (HNODE qwComposed, double dX, double dY, double dZ, double dW);
SNEEZE_DEPRECATED ("scheduled for removal; use Node_Scale_Set")
void Node_Scale      (HNODE qwComposed, double dScale);
SNEEZE_DEPRECATED ("scheduled for removal; use Node_Scale_Axes_Set")
void Node_Scale_Axes (HNODE qwComposed, double dX, double dY, double dZ);
SNEEZE_DEPRECATED ("scheduled for removal; use Node_Bound_Set")
void Node_Bound      (HNODE qwComposed, double dX, double dY, double dZ);
SNEEZE_DEPRECATED ("scheduled for removal; use Node_Name_Set")
void Node_Name       (HNODE qwComposed, const char* sName);
SNEEZE_DEPRECATED ("scheduled for removal; use Node_Resource_Set")
void Node_Resource   (HNODE qwComposed, const char* sUrl);
SNEEZE_DEPRECATED ("scheduled for removal; use Node_Panel_Set")
void Node_Panel      (HNODE qwComposed, const char* sRml);

#undef SNEEZE_DEPRECATED

// Reads of the stored values. C has no overloads, so the reads take _Get.
// Numeric reads return false when the node is gone. Node_Scale_Get is
// d3Scale[0], the factor Node_Scale_Set writes on every axis. String reads are
// malloc'd and NUL-terminated (caller frees), or NULL when unset or the node
// is gone -- the same contract as Data_Get.
bool  Node_Position_Get   (HNODE qwComposed, double* pX, double* pY, double* pZ);
bool  Node_Rotation_Get   (HNODE qwComposed, double* pX, double* pY, double* pZ, double* pW);
bool  Node_Scale_Get      (HNODE qwComposed, double* pScale);
bool  Node_Scale_Axes_Get (HNODE qwComposed, double* pX, double* pY, double* pZ);
bool  Node_Bound_Get      (HNODE qwComposed, double* pX, double* pY, double* pZ);
char* Node_Name_Get       (HNODE qwComposed);
char* Node_Resource_Get   (HNODE qwComposed);
char* Node_Panel_Get      (HNODE qwComposed);

uint16_t Node_Class    (HNODE qwComposed);
uint64_t Node_ObjectIx (HNODE qwComposed);
bool     Node_IsValid  (HNODE qwComposed);          // false only if the creating call failed

// ---------------------------------------------------------------------------
// MOMENT - the 44-byte guest-resident wall-clock value produced by CHRONO. It
// is the raw ABI struct (SNEEZE_ABI_MOMENT), held by value and read locally: a
// constructor fills both scalar forms (tm, dt) plus the full UTC and local
// calendar breakdowns in one host call, so every getter reads a cached field
// with no crossing. Setters re-cross (the host owns all civil normalization)
// and rewrite the struct in place, matching JavaScript Date's mutable semantics.
// A zeroed MOMENT (Moment_IsValid == false) is the invalid sentinel. The
// formatters return a malloc'd, NUL-terminated string the caller frees with
// free() (empty string, never NULL, on failure).
// ---------------------------------------------------------------------------

typedef SNEEZE_ABI_MOMENT SNEEZE_MOMENT;

SNEEZE_MOMENT Moment_Null      (void);
SNEEZE_MOMENT Moment_From_Time (int64_t tm);                     // tm: 1/64 s since 1601, UTC
SNEEZE_MOMENT Moment_From_Date (int64_t dt);                     // dt: Unix ms, UTC
SNEEZE_MOMENT Moment_From_Parts (int32_t nYear, int32_t nMonth, int32_t nDay, int32_t nHour, int32_t nMinute, int32_t nSecond, enum eSNEEZE_ABI_CHRONO_ZONE eZone);
SNEEZE_MOMENT Moment_Parse     (const char* sText, enum eSNEEZE_ABI_CHRONO_ZONE eZone);

bool    Moment_IsValid     (const SNEEZE_MOMENT* pMoment);       // false for the zeroed sentinel
int64_t Moment_Time        (const SNEEZE_MOMENT* pMoment);       // tm scalar (1/64 s since 1601)
int64_t Moment_Date        (const SNEEZE_MOMENT* pMoment);       // dt scalar (Unix ms)
int32_t Moment_Zone_Offset (const SNEEZE_MOMENT* pMoment);       // local offset from UTC, minutes

// Local calendar accessors (JS Date getFullYear/getMonth/... family).
int32_t Moment_Year    (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Month   (const SNEEZE_MOMENT* pMoment);           // 1-12
int32_t Moment_Day     (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Weekday (const SNEEZE_MOMENT* pMoment);           // 0-6 (0 = Sunday)
int32_t Moment_Hour    (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Minute  (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Second  (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Milli   (const SNEEZE_MOMENT* pMoment);           // sub-second, ms
int32_t Moment_Tick    (const SNEEZE_MOMENT* pMoment);           // sub-second, 1/64 s

// UTC calendar accessors (JS Date getUTCFullYear/... family).
int32_t Moment_Year_Utc    (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Month_Utc   (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Day_Utc     (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Weekday_Utc (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Hour_Utc    (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Minute_Utc  (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Second_Utc  (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Milli_Utc   (const SNEEZE_MOMENT* pMoment);
int32_t Moment_Tick_Utc    (const SNEEZE_MOMENT* pMoment);

// Local mutators (JS Date set* family). Each substitutes one component into the
// cached local breakdown and re-sends the whole set; the host renormalizes and
// rewrites both breakdowns + scalars in place.
void Moment_Year_Set   (SNEEZE_MOMENT* pMoment, int32_t nYear);
void Moment_Month_Set  (SNEEZE_MOMENT* pMoment, int32_t nMonth);
void Moment_Day_Set    (SNEEZE_MOMENT* pMoment, int32_t nDay);
void Moment_Hour_Set   (SNEEZE_MOMENT* pMoment, int32_t nHour);
void Moment_Minute_Set (SNEEZE_MOMENT* pMoment, int32_t nMinute);
void Moment_Second_Set (SNEEZE_MOMENT* pMoment, int32_t nSecond);
void Moment_Milli_Set  (SNEEZE_MOMENT* pMoment, int32_t nMilli);
void Moment_Tick_Set   (SNEEZE_MOMENT* pMoment, int32_t nTick);

// UTC mutators (JS Date setUTC* family).
void Moment_Year_Utc_Set   (SNEEZE_MOMENT* pMoment, int32_t nYear);
void Moment_Month_Utc_Set  (SNEEZE_MOMENT* pMoment, int32_t nMonth);
void Moment_Day_Utc_Set    (SNEEZE_MOMENT* pMoment, int32_t nDay);
void Moment_Hour_Utc_Set   (SNEEZE_MOMENT* pMoment, int32_t nHour);
void Moment_Minute_Utc_Set (SNEEZE_MOMENT* pMoment, int32_t nMinute);
void Moment_Second_Utc_Set (SNEEZE_MOMENT* pMoment, int32_t nSecond);
void Moment_Milli_Utc_Set  (SNEEZE_MOMENT* pMoment, int32_t nMilli);
void Moment_Tick_Utc_Set   (SNEEZE_MOMENT* pMoment, int32_t nTick);

void Moment_Date_Set (SNEEZE_MOMENT* pMoment, int64_t dt);       // whole instant from dt (JS setTime)

// Formatters. String_Iso / Json render guest-side from the cached UTC breakdown
// (no host crossing); Format / String / String_Utc cross to the host formatter.
// All return a malloc'd, NUL-terminated string the caller frees with free().
char* Moment_String_Iso (const SNEEZE_MOMENT* pMoment);          // YYYY-MM-DDTHH:MM:SS.mmmZ (JS toISOString)
char* Moment_Json       (const SNEEZE_MOMENT* pMoment);          // same as String_Iso (JS toJSON)
char* Moment_Format     (const SNEEZE_MOMENT* pMoment, enum eSNEEZE_ABI_CHRONO_ZONE eZone, const char* sSpec);
char* Moment_String     (const SNEEZE_MOMENT* pMoment);          // local default (JS toString)
char* Moment_String_Utc (const SNEEZE_MOMENT* pMoment);          // UTC default (JS toUTCString)

// ---------------------------------------------------------------------------
// CHRONO - the wall clock and the calendar (civil) logic behind a MOMENT. Bare
// scalars (Time/Date) skip the struct; Now fills a fresh MOMENT.
// ---------------------------------------------------------------------------

int64_t       Chrono_Time (HOST* pHost);                  // tm scalar (1/64 s since 1601, UTC)
int64_t       Chrono_Date (HOST* pHost);                  // dt scalar (Unix ms, UTC)
SNEEZE_MOMENT Chrono_Now  (HOST* pHost);                  // "now" as a filled MOMENT

// ---------------------------------------------------------------------------
// PERFORMANCE - the monotonic high-resolution clock (JS performance). Now is a
// 100 ns count since a per-fabric origin; Origin is the wall MOMENT at that t0.
// ---------------------------------------------------------------------------

int64_t       Performance_Now    (HOST* pHost);           // 100 ns since origin, monotonic
SNEEZE_MOMENT Performance_Origin (HOST* pHost);           // wall MOMENT at t0 (JS timeOrigin)

// ---------------------------------------------------------------------------
// TIMER - one-shot (Set) and repeating (Interval) callbacks. Both return a
// twTimerIx (0 = failure) and echo qwParam on the fire delivered to
// Instance_Timer. nValue is interpreted per eUnit (ticks 1/64 s, ms, or Hertz).
// ---------------------------------------------------------------------------

uint64_t Timer_Set      (HOST* pHost, int32_t nValue, enum eSNEEZE_ABI_TIMER_UNIT eUnit, uint64_t qwParam);
uint64_t Timer_Interval (HOST* pHost, int32_t nValue, enum eSNEEZE_ABI_TIMER_UNIT eUnit, uint64_t qwParam);
bool     Timer_Clear    (HOST* pHost, uint64_t twTimerIx);

// ---------------------------------------------------------------------------
// NETWORK - the fabric's window onto the network. Request_Open returns an
// HREQUEST (0 = refused) naming one HTTP exchange, shaped like the browser's
// XMLHttpRequest: configure it, send it, and read the answer when
// Instance_Request fires.
//
// A URL is resolved against the fabric's own URL, exactly like a node's resource
// or a module reference, so "api/state" means the fabric's folder and
// "/api/state" means the host root. The _Ex form additionally pins the response
// to a subresource-integrity hash ("sha256-<hex>"), failing the request if the
// bytes do not match. A GET is cached like any other engine fetch; every other
// verb bypasses the cache.
//
// Socket_Open returns an HSOCKET (0 = refused) naming one WebSocket connection.
// Unlike a request URL, a socket URL is not resolved: it must be an absolute
// ws:// or wss:// URL, the same rule the browser's WebSocket constructor
// applies. The _Ex form offers subprotocols, comma-separated in order of
// preference.
// ---------------------------------------------------------------------------

HREQUEST Network_Request_Open    (HOST* pHost, enum eSNEEZE_ABI_REQUEST_VERB eVerb, const char* sUrl);
HREQUEST Network_Request_Open_Ex (HOST* pHost, enum eSNEEZE_ABI_REQUEST_VERB eVerb, const char* sUrl, const char* sIntegrity);

HSOCKET  Network_Socket_Open     (HOST* pHost, const char* sUrl);
HSOCKET  Network_Socket_Open_Ex  (HOST* pHost, const char* sUrl, const char* sProtocol);

HIO      Network_Io_Open         (HOST* pHost, const char* sUrl);

// ---------------------------------------------------------------------------
// REQUEST - one HTTP exchange, addressed by its HREQUEST. Request_Close is the
// mirror of Network_Request_Open and must be called, or the host keeps the
// response buffered for the fabric's life. Request_Abort stops delivery to this
// module but leaves the handle alive to be read and closed.
//
// Header/Timeout configuration must happen before the send; Send is once per
// handle, and a body is meaningless on a GET or HEAD. The response getters are
// meaningful once Instance_Request has fired; before that Request_State reports
// IDLE or SENDING and the rest read empty or zero.
//
// Request_Status_Text / Request_Url / Request_Header / Request_Header_All /
// Request_Content_Type / Request_Error / Request_Text return a malloc'd,
// NUL-terminated string the caller frees with free() (NULL if there is nothing
// to report). Request_Body returns a malloc'd buffer and writes its length to
// pnSize (NULL, with *pnSize 0, for an empty body).
// ---------------------------------------------------------------------------

bool Request_Header_Set  (HREQUEST hRequest, const char* sName, const char* sValue);
bool Request_Timeout_Set (HREQUEST hRequest, int32_t nMilli);

bool Request_Send        (HREQUEST hRequest);
bool Request_Send_Text   (HREQUEST hRequest, const char* sText);
bool Request_Send_Bytes  (HREQUEST hRequest, const uint8_t* aByte, int32_t nSize);

bool Request_Abort       (HREQUEST hRequest);
bool Request_Close       (HREQUEST hRequest);

enum eSNEEZE_ABI_REQUEST_STATE Request_State (HREQUEST hRequest);

int32_t  Request_Status       (HREQUEST hRequest);              // HTTP status, 0 if it never answered
char*    Request_Status_Text  (HREQUEST hRequest);              // reason phrase for the status
char*    Request_Url          (HREQUEST hRequest);              // final URL, after redirects
char*    Request_Header       (HREQUEST hRequest, const char* sName);
char*    Request_Header_All   (HREQUEST hRequest);              // CRLF-separated "Name: value" lines
uint8_t* Request_Body         (HREQUEST hRequest, int32_t* pnSize);
char*    Request_Text         (HREQUEST hRequest);              // body as text (XHR responseText)
int64_t  Request_Size         (HREQUEST hRequest);
char*    Request_Content_Type (HREQUEST hRequest);
char*    Request_Error        (HREQUEST hRequest);              // transport error, NULL on success
bool     Request_IsCached     (HREQUEST hRequest);
bool     Request_IsValid      (HREQUEST hRequest);              // false only if the open failed

// ---------------------------------------------------------------------------
// SOCKET - one WebSocket connection, addressed by its HSOCKET. Two calls end a
// socket and they are not the same one: Socket_Close runs the closing handshake
// and leaves the handle readable, so a guest can still ask what the close code
// was; Socket_Free is the mirror of Network_Socket_Open and must be called, or
// the host holds the connection for the fabric's life.
//
// Sending only works on an OPEN socket - before Instance_Socket_Opened fires it
// is refused, exactly as the browser throws. Every Instance_Socket_Received must
// be followed by a Socket_Recv: a message stays queued until it is taken, and a
// guest that stops taking them eventually overflows the queue, after which
// messages are dropped and Socket_Error says so.
//
// Socket_Recv returns a malloc'd buffer and writes its length to pnSize (NULL,
// with *pnSize 0, when nothing is waiting). Socket_Recv_Text, Socket_Url,
// Socket_Protocol and Socket_Error return a malloc'd, NUL-terminated string the
// caller frees with free() (NULL when there is nothing to report).
// ---------------------------------------------------------------------------

bool Socket_Send_Text  (HSOCKET hSocket, const char* sText);
bool Socket_Send_Bytes (HSOCKET hSocket, const uint8_t* aByte, int32_t nSize);

bool Socket_Close      (HSOCKET hSocket, int32_t wCode, const char* sReason);  // 1000 = normal, reason capped at 123 bytes
bool Socket_Free       (HSOCKET hSocket);

enum eSNEEZE_ABI_SOCKET_STATE Socket_State (HSOCKET hSocket);   // mirrors WebSocket.readyState

uint8_t* Socket_Recv      (HSOCKET hSocket, int32_t* pnSize);
char*    Socket_Recv_Text (HSOCKET hSocket);
int64_t  Socket_Buffered  (HSOCKET hSocket);                    // bytes queued but not yet sent
char*    Socket_Url       (HSOCKET hSocket);
char*    Socket_Protocol  (HSOCKET hSocket);                    // negotiated subprotocol, NULL if none
char*    Socket_Error     (HSOCKET hSocket);                    // NULL unless something failed
bool     Socket_IsValid   (HSOCKET hSocket);                    // false only if the open failed

// ---------------------------------------------------------------------------
// IO - one Socket.IO connection, addressed by its HIO. The host runs official
// socket.io-client. Emit is fire-and-forget; Emit_Ex requests an ack and echoes
// qwParam on Instance_Io_Acked (0 is a valid cookie). Two queues: events
// (Recv_Event then Recv) and acks (Recv_Ack after Instance_Io_Acked). Io_Close
// disconnects and leaves the handle readable; Io_Free is the mirror of
// Network_Io_Open.
//
// The URL must be an absolute http:// or https:// URL and is not resolved
// against the fabric. String getters and Recv buffers are malloc'd; the caller
// frees them with free() (NULL when there is nothing to report).
// ---------------------------------------------------------------------------

bool Io_Emit_Text      (HIO hIo, const char* sEvent, const char* sText);
bool Io_Emit_Bytes     (HIO hIo, const char* sEvent, const uint8_t* aByte, int32_t nSize);
bool Io_Emit_Text_Ex   (HIO hIo, const char* sEvent, const char* sText, uint64_t qwParam);
bool Io_Emit_Bytes_Ex  (HIO hIo, const char* sEvent, const uint8_t* aByte, int32_t nSize, uint64_t qwParam);

bool Io_Close          (HIO hIo);
bool Io_Free           (HIO hIo);

enum eSNEEZE_ABI_IO_STATE Io_State (HIO hIo);

char*    Io_Recv_Event    (HIO hIo);
uint8_t* Io_Recv          (HIO hIo, int32_t* pnSize);
char*    Io_Recv_Text     (HIO hIo);
uint8_t* Io_Recv_Ack      (HIO hIo, int32_t* pnSize);
char*    Io_Recv_Ack_Text (HIO hIo);
int64_t  Io_Buffered      (HIO hIo);
char*    Io_Url           (HIO hIo);
char*    Io_Error         (HIO hIo);
bool     Io_IsValid       (HIO hIo);

// ---------------------------------------------------------------------------
// Snapshot views - the immutable Open snapshot, parsed once (privately) before
// Instance_Open runs. Every getter returns a stable pointer valid until the next
// Open; a missing field yields an empty string (never NULL). All take HOST*
// for call-site symmetry; the SDK currently holds one global snapshot (the
// most-recently-opened fabric), mirroring the Rust SDK.
// ---------------------------------------------------------------------------

// LOCATION - the launching resource's reference URL, split into parts.
const char* Location_Href     (HOST* pHost);
const char* Location_Protocol (HOST* pHost);
const char* Location_Host     (HOST* pHost);
const char* Location_Pathname (HOST* pHost);
const char* Location_Origin   (HOST* pHost);

// RESOURCE - the launching resource's identity.
uint64_t    Resource_Id   (HOST* pHost);
const char* Resource_Name (HOST* pHost);

// CONTAINER - container identity and trust (Trust is an eSNEEZE_ABI_TRUST value).
const char* Container_Name                (HOST* pHost);
const char* Container_Organization        (HOST* pHost);
const char* Container_OrganizationHash    (HOST* pHost);
const char* Container_Persona             (HOST* pHost);
const char* Container_PersonaHash         (HOST* pHost);
const char* Container_Fingerprint         (HOST* pHost);
int32_t     Container_Trust               (HOST* pHost);
const char* Container_DisplayName         (HOST* pHost);
const char* Container_DisplayOrganization (HOST* pHost);

// SIGNATURE - the MSF verification result.
const char* Signature_Algorithm      (HOST* pHost);
bool        Signature_IsValid        (HOST* pHost);
bool        Signature_IsChainTrusted (HOST* pHost);
bool        Signature_IsChainExpired (HOST* pHost);

// AGENT - host-supplied identity (a navigator analog).
const char* Agent_Browser_Name    (HOST* pHost);
const char* Agent_Browser_Version (HOST* pHost);
const char* Agent_Engine_Name     (HOST* pHost);
const char* Agent_Engine_Version  (HOST* pHost);
const char* Agent_Platform        (HOST* pHost);
const char* Agent_Language        (HOST* pHost);

// MODULE - declared WASM modules (url + SRI hash).
int32_t     Modules_Count (HOST* pHost);
const char* Module_Url    (HOST* pHost, int32_t nIz);
const char* Module_Hash   (HOST* pHost, int32_t nIz);

#ifdef __cplusplus
} // extern "C"
#endif

#endif // SNEEZE_H
