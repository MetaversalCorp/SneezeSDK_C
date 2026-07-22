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

// The typed snapshot views. Snapshot_Load parses the Open JSON once into the
// single owned SNEEZE_SNAPSHOT store; the public getters read its sections. Every
// field is defaulted, so a missing, partial, or rearranged blob yields empty
// values rather than a failure. Mirrors sdk/rust/src/snapshot.rs.

#include <stdlib.h>
#include <string.h>

#include "sneeze.h"
#include "sneeze_json.h"
#include "sneeze_snapshot.h"

// ---------------------------------------------------------------------------
// The parsed store (owned copies of every string, independent of the transient
// blob). One per module instance, replaced on each Open - the same single-store
// model as the Rust SDK.
// ---------------------------------------------------------------------------

typedef struct tagSNEEZE_SNAPSHOT_RESOURCE
{
   char*                                                    sId;             // decimal string on the wire
   char*                                                    sName;
   char*                                                    sReference;
}
SNEEZE_SNAPSHOT_RESOURCE;

typedef struct tagSNEEZE_SNAPSHOT_CONTAINER
{
   char*                                                    sContainer;
   char*                                                    sOrganization;
   char*                                                    sOrganizationHash;
   char*                                                    sPersona;
   char*                                                    sPersonaHash;
   char*                                                    sFingerprint;
   int32_t                                                  nTrust;
}
SNEEZE_SNAPSHOT_CONTAINER;

typedef struct tagSNEEZE_SNAPSHOT_SIGNATURE
{
   char*                                                    sAlgorithm;
   bool                                                     bSignatureValid;
   bool                                                     bChainTrusted;
   bool                                                     bChainExpired;
}
SNEEZE_SNAPSHOT_SIGNATURE;

typedef struct tagSNEEZE_SNAPSHOT_AGENT
{
   char*                                                    sBrowser_Name;
   char*                                                    sBrowser_Version;
   char*                                                    sEngine_Name;
   char*                                                    sEngine_Version;
   char*                                                    sPlatform;
   char*                                                    sLanguage;
}
SNEEZE_SNAPSHOT_AGENT;

typedef struct tagSNEEZE_SNAPSHOT_SERVICE
{
   char*                                                    sName;
   char*                                                    sType;
   char*                                                    sEndpoint;
   char**                                                   asModule;
   int32_t                                                  nModule;
}
SNEEZE_SNAPSHOT_SERVICE;

typedef struct tagSNEEZE_SNAPSHOT_MODULE
{
   char*                                                    sUrl;
   char*                                                    sHash;
}
SNEEZE_SNAPSHOT_MODULE;

typedef struct tagSNEEZE_SNAPSHOT
{
   SNEEZE_SNAPSHOT_RESOURCE                                  Resource;
   SNEEZE_SNAPSHOT_CONTAINER                                 Container;
   SNEEZE_SNAPSHOT_SIGNATURE                                 Signature;
   SNEEZE_SNAPSHOT_AGENT                                     Agent;
   SNEEZE_SNAPSHOT_SERVICE*                                  aService;
   int32_t                                                  nService;
   SNEEZE_SNAPSHOT_MODULE*                                   aModule;
   int32_t                                                  nModule;

   // Derived, computed once at load so the getters return stable pointers.
   char*                                                    sLocation_Href;
   char*                                                    sLocation_Protocol;
   char*                                                    sLocation_Host;
   char*                                                    sLocation_Pathname;
   char*                                                    sLocation_Origin;
   char*                                                    sContainer_DisplayName;
   char*                                                    sContainer_DisplayOrganization;
}
SNEEZE_SNAPSHOT;

static SNEEZE_SNAPSHOT* g_pSnapshot = NULL;

// A permanently-empty store so the getters have something to read before the
// first Open (or if a parse allocation fails). All pointers NULL, all counts 0.
static const SNEEZE_SNAPSHOT g_EmptyStore;

static const SNEEZE_SNAPSHOT* Store (void)
{
   const SNEEZE_SNAPSHOT* pResult = &g_EmptyStore;

   if (g_pSnapshot != NULL)
   {
      pResult = g_pSnapshot;
   }

   return pResult;
}

static const char* Safe (const char* sText)
{
   return (sText != NULL) ? sText : "";
}

// ---------------------------------------------------------------------------
// Small owned-string utilities.
// ---------------------------------------------------------------------------

static char* Dup_String (const char* sText)
{
   const char* sSafe   = (sText != NULL) ? sText : "";
   size_t      nLength = strlen (sSafe);
   char*       sResult = (char*) malloc (nLength + 1);

   if (sResult != NULL)
   {
      memcpy (sResult, sSafe, nLength + 1);
   }

   return sResult;
}

static char* Substr (const char* sText, size_t nStart, size_t nLength)
{
   char* sResult = (char*) malloc (nLength + 1);

   if (sResult != NULL)
   {
      memcpy (sResult, sText + nStart, nLength);
      sResult[nLength] = '\0';
   }

   return sResult;
}

static char* Concat2 (const char* sA, const char* sB)
{
   const char* sSafeA = Safe (sA);
   const char* sSafeB = Safe (sB);
   size_t      nA     = strlen (sSafeA);
   size_t      nB     = strlen (sSafeB);
   char*       sResult = (char*) malloc (nA + nB + 1);

   if (sResult != NULL)
   {
      memcpy (sResult,      sSafeA, nA);
      memcpy (sResult + nA, sSafeB, nB + 1);
   }

   return sResult;
}

static char* Concat3 (const char* sA, const char* sB, const char* sC)
{
   const char* sSafeA = Safe (sA);
   const char* sSafeB = Safe (sB);
   const char* sSafeC = Safe (sC);
   size_t      nA     = strlen (sSafeA);
   size_t      nB     = strlen (sSafeB);
   size_t      nC     = strlen (sSafeC);
   char*       sResult = (char*) malloc (nA + nB + nC + 1);

   if (sResult != NULL)
   {
      memcpy (sResult,           sSafeA, nA);
      memcpy (sResult + nA,      sSafeB, nB);
      memcpy (sResult + nA + nB, sSafeC, nC + 1);
   }

   return sResult;
}

static char* Member_String (const SNEEZE_JSON* pObject, const char* sKey)
{
   return Dup_String (Json_As_String (Json_Member (pObject, sKey)));
}

static size_t Linear_Memory_Size (void)
{
   return ((size_t) __builtin_wasm_memory_size (0)) * 65536u;
}

// Copy the Open snapshot out of guest linear memory. Returns false if the range
// is invalid (would trap on memcpy) or allocation fails.
static bool Snapshot_Copy (int32_t nOffset, int32_t nSize, char** psText)
{
   bool  bResult = false;
   char* sText   = NULL;

   if (psText != NULL)
   {
      if (nSize > 0)
      {
         if ((nOffset >= 0)  &&  ((size_t) nOffset + (size_t) nSize <= Linear_Memory_Size ()))
         {
            sText = (char*) malloc ((size_t) nSize + 1);

            if (sText != NULL)
            {
               memcpy (sText, (const void*) (uintptr_t) (uint32_t) nOffset, (size_t) nSize);
               sText[nSize] = '\0';
               bResult      = true;
            }
         }
      }
      else
      {
         sText   = Dup_String ("");
         bResult = (sText != NULL);
      }

      *psText = sText;
   }

   return bResult;
}

// ---------------------------------------------------------------------------
// LOCATION - split the launching resource's reference URL into parts, the twin
// of the Rust LOCATION::New parser (protocol / host / pathname / origin).
// ---------------------------------------------------------------------------

static void Location_Compute (SNEEZE_SNAPSHOT* pStore, const char* sUrl)
{
   const char* sSafe     = (sUrl != NULL) ? sUrl : "";
   const char* pScheme   = strstr (sSafe, "://");
   char*       sProtocol = Dup_String ("");
   char*       sHost     = Dup_String ("");
   char*       sPathname = Dup_String ("/");

   pStore->sLocation_Href = Dup_String (sSafe);

   if (pScheme != NULL)
   {
      size_t      nScheme = (size_t) (pScheme - sSafe);
      const char* sRest   = pScheme + 3;
      const char* pSlash  = strchr (sRest, '/');
      char*       sScheme = Substr (sSafe, 0, nScheme);

      free (sProtocol);
      sProtocol = Concat2 (sScheme, ":");
      free (sScheme);

      if (pSlash != NULL)
      {
         size_t nHost = (size_t) (pSlash - sRest);

         free (sHost);
         free (sPathname);
         sHost     = Substr (sRest, 0, nHost);
         sPathname = Dup_String (pSlash);
      }
      else
      {
         free (sHost);
         sHost = Dup_String (sRest);                        // pathname stays "/"
      }
   }
   else
   {
      free (sPathname);
      sPathname = Dup_String (sSafe);                       // no scheme: whole url is the path
   }

   pStore->sLocation_Protocol = sProtocol;
   pStore->sLocation_Host     = sHost;
   pStore->sLocation_Pathname = sPathname;

   if (strlen (Safe (sProtocol)) == 0)
   {
      pStore->sLocation_Origin = Dup_String ("");
   }
   else
   {
      pStore->sLocation_Origin = Concat3 (sProtocol, "//", sHost);
   }
}

// ---------------------------------------------------------------------------
// Parse / free the store.
// ---------------------------------------------------------------------------

static void Container_Displays (SNEEZE_SNAPSHOT* pStore)
{
   const char* sOrg = (pStore->Container.nTrust >= kSNEEZE_ABI_TRUST_EXPIRED)
                    ? Safe (pStore->Container.sOrganization)
                    : Safe (pStore->Container.sOrganizationHash);

   pStore->sContainer_DisplayName         = Concat3 (sOrg, "/", Safe (pStore->Container.sContainer));
   pStore->sContainer_DisplayOrganization = Dup_String (sOrg);
}

static void Services_Parse (SNEEZE_SNAPSHOT* pStore, const SNEEZE_JSON* pRoot)
{
   const SNEEZE_JSON* pServices = Json_Member (pRoot, "Services");
   int32_t            nService  = Json_Length (pServices);

   if (nService > 0)
   {
      SNEEZE_SNAPSHOT_SERVICE* aService = (SNEEZE_SNAPSHOT_SERVICE*) calloc ((size_t) nService, sizeof (SNEEZE_SNAPSHOT_SERVICE));

      if (aService != NULL)
      {
         int32_t nIz = 0;

         while (nIz < nService)
         {
            const SNEEZE_JSON* pService = Json_Index (pServices, nIz);
            const SNEEZE_JSON* pModules = Json_Member (pService, "aModules");
            int32_t            nModule  = Json_Length (pModules);

            aService[nIz].sName     = Member_String (pService, "sName");
            aService[nIz].sType     = Member_String (pService, "sType");
            aService[nIz].sEndpoint = Member_String (pService, "sEndpoint");
            aService[nIz].asModule  = NULL;
            aService[nIz].nModule   = 0;

            if (nModule > 0)
            {
               char** asModule = (char**) calloc ((size_t) nModule, sizeof (char*));

               if (asModule != NULL)
               {
                  int32_t nIzModule = 0;

                  while (nIzModule < nModule)
                  {
                     asModule[nIzModule] = Dup_String (Json_As_String (Json_Index (pModules, nIzModule)));
                     nIzModule++;
                  }

                  aService[nIz].asModule = asModule;
                  aService[nIz].nModule  = nModule;
               }
            }

            nIz++;
         }

         pStore->aService = aService;
         pStore->nService = nService;
      }
   }
}

static void Modules_Parse (SNEEZE_SNAPSHOT* pStore, const SNEEZE_JSON* pRoot)
{
   const SNEEZE_JSON* pModules = Json_Member (pRoot, "Modules");
   int32_t            nModule  = Json_Length (pModules);

   if (nModule > 0)
   {
      SNEEZE_SNAPSHOT_MODULE* aModule = (SNEEZE_SNAPSHOT_MODULE*) calloc ((size_t) nModule, sizeof (SNEEZE_SNAPSHOT_MODULE));

      if (aModule != NULL)
      {
         int32_t nIz = 0;

         while (nIz < nModule)
         {
            const SNEEZE_JSON* pModule = Json_Index (pModules, nIz);

            aModule[nIz].sUrl  = Member_String (pModule, "sUrl");
            aModule[nIz].sHash = Member_String (pModule, "sHash");

            nIz++;
         }

         pStore->aModule = aModule;
         pStore->nModule = nModule;
      }
   }
}

static SNEEZE_SNAPSHOT* Snapshot_Build (const SNEEZE_JSON* pRoot)
{
   SNEEZE_SNAPSHOT* pStore = (SNEEZE_SNAPSHOT*) calloc (1, sizeof (SNEEZE_SNAPSHOT));

   if (pStore != NULL)
   {
      const SNEEZE_JSON* pResource  = Json_Member (pRoot, "Resource");
      const SNEEZE_JSON* pContainer = Json_Member (pRoot, "Container");
      const SNEEZE_JSON* pSignature = Json_Member (pRoot, "Signature");
      const SNEEZE_JSON* pAgent     = Json_Member (pRoot, "Agent");

      pStore->Resource.sId        = Member_String (pResource, "qwResource");
      pStore->Resource.sName      = Member_String (pResource, "sName");
      pStore->Resource.sReference = Member_String (pResource, "sReference");

      pStore->Container.sContainer        = Member_String (pContainer, "sContainer");
      pStore->Container.sOrganization     = Member_String (pContainer, "sOrganization");
      pStore->Container.sOrganizationHash = Member_String (pContainer, "sOrganizationHash");
      pStore->Container.sPersona          = Member_String (pContainer, "sPersona");
      pStore->Container.sPersonaHash      = Member_String (pContainer, "sPersonaHash");
      pStore->Container.sFingerprint      = Member_String (pContainer, "sFingerprint");
      pStore->Container.nTrust            = (int32_t) Json_As_Number (Json_Member (pContainer, "eTrust"));

      pStore->Signature.sAlgorithm      = Member_String (pSignature, "sAlgorithm");
      pStore->Signature.bSignatureValid = Json_As_Bool (Json_Member (pSignature, "bSignatureValid"));
      pStore->Signature.bChainTrusted   = Json_As_Bool (Json_Member (pSignature, "bChainTrusted"));
      pStore->Signature.bChainExpired   = Json_As_Bool (Json_Member (pSignature, "bChainExpired"));

      pStore->Agent.sBrowser_Name    = Member_String (pAgent, "sBrowser_Name");
      pStore->Agent.sBrowser_Version = Member_String (pAgent, "sBrowser_Version");
      pStore->Agent.sEngine_Name     = Member_String (pAgent, "sEngine_Name");
      pStore->Agent.sEngine_Version  = Member_String (pAgent, "sEngine_Version");
      pStore->Agent.sPlatform        = Member_String (pAgent, "sPlatform");
      pStore->Agent.sLanguage        = Member_String (pAgent, "sLanguage");

      Services_Parse (pStore, pRoot);
      Modules_Parse  (pStore, pRoot);

      Location_Compute   (pStore, Safe (pStore->Resource.sReference));
      Container_Displays (pStore);
   }

   return pStore;
}

static void Snapshot_Free (SNEEZE_SNAPSHOT* pStore)
{
   if (pStore != NULL)
   {
      int32_t nIz = 0;

      free (pStore->Resource.sId);
      free (pStore->Resource.sName);
      free (pStore->Resource.sReference);

      free (pStore->Container.sContainer);
      free (pStore->Container.sOrganization);
      free (pStore->Container.sOrganizationHash);
      free (pStore->Container.sPersona);
      free (pStore->Container.sPersonaHash);
      free (pStore->Container.sFingerprint);

      free (pStore->Signature.sAlgorithm);

      free (pStore->Agent.sBrowser_Name);
      free (pStore->Agent.sBrowser_Version);
      free (pStore->Agent.sEngine_Name);
      free (pStore->Agent.sEngine_Version);
      free (pStore->Agent.sPlatform);
      free (pStore->Agent.sLanguage);

      while (nIz < pStore->nService)
      {
         int32_t nIzModule = 0;

         free (pStore->aService[nIz].sName);
         free (pStore->aService[nIz].sType);
         free (pStore->aService[nIz].sEndpoint);

         while (nIzModule < pStore->aService[nIz].nModule)
         {
            free (pStore->aService[nIz].asModule[nIzModule]);
            nIzModule++;
         }
         free (pStore->aService[nIz].asModule);

         nIz++;
      }
      free (pStore->aService);

      nIz = 0;
      while (nIz < pStore->nModule)
      {
         free (pStore->aModule[nIz].sUrl);
         free (pStore->aModule[nIz].sHash);
         nIz++;
      }
      free (pStore->aModule);

      free (pStore->sLocation_Href);
      free (pStore->sLocation_Protocol);
      free (pStore->sLocation_Host);
      free (pStore->sLocation_Pathname);
      free (pStore->sLocation_Origin);
      free (pStore->sContainer_DisplayName);
      free (pStore->sContainer_DisplayOrganization);

      free (pStore);
   }
}

void Snapshot_Load (int32_t nOffset, int32_t nSize)
{
   char*        sText  = NULL;
   bool         bCopied = Snapshot_Copy (nOffset, nSize, &sText);
   const char*  sParse = "{}";

   if (bCopied  &&  (sText != NULL))
   {
      sParse = sText;
   }

   {
      SNEEZE_JSON*     pRoot  = Json_Parse (sParse);
      SNEEZE_SNAPSHOT* pStore = Snapshot_Build (pRoot);

      Snapshot_Free (g_pSnapshot);
      g_pSnapshot = pStore;

      Json_Free (pRoot);
   }

   free (sText);
}

// ---------------------------------------------------------------------------
// Public getters. All accept HFABRIC for call-site symmetry; the SDK holds one
// global snapshot (the most-recently-opened fabric), mirroring the Rust SDK.
// ---------------------------------------------------------------------------

const char* Location_Href     (HFABRIC twFabricIx) { (void) twFabricIx; return Safe (Store ()->sLocation_Href); }
const char* Location_Protocol (HFABRIC twFabricIx) { (void) twFabricIx; return Safe (Store ()->sLocation_Protocol); }
const char* Location_Host     (HFABRIC twFabricIx) { (void) twFabricIx; return Safe (Store ()->sLocation_Host); }
const char* Location_Pathname (HFABRIC twFabricIx) { (void) twFabricIx; return Safe (Store ()->sLocation_Pathname); }
const char* Location_Origin   (HFABRIC twFabricIx) { (void) twFabricIx; return Safe (Store ()->sLocation_Origin); }

uint64_t Resource_Id (HFABRIC twFabricIx)
{
   (void) twFabricIx;

   return strtoull (Safe (Store ()->Resource.sId), NULL, 10);
}

const char* Resource_Name (HFABRIC twFabricIx) { (void) twFabricIx; return Safe (Store ()->Resource.sName); }

const char* Container_Name                (HFABRIC twFabricIx) { (void) twFabricIx; return Safe (Store ()->Container.sContainer); }
const char* Container_Organization        (HFABRIC twFabricIx) { (void) twFabricIx; return Safe (Store ()->Container.sOrganization); }
const char* Container_OrganizationHash    (HFABRIC twFabricIx) { (void) twFabricIx; return Safe (Store ()->Container.sOrganizationHash); }
const char* Container_Persona             (HFABRIC twFabricIx) { (void) twFabricIx; return Safe (Store ()->Container.sPersona); }
const char* Container_PersonaHash         (HFABRIC twFabricIx) { (void) twFabricIx; return Safe (Store ()->Container.sPersonaHash); }
const char* Container_Fingerprint         (HFABRIC twFabricIx) { (void) twFabricIx; return Safe (Store ()->Container.sFingerprint); }
int32_t     Container_Trust               (HFABRIC twFabricIx) { (void) twFabricIx; return Store ()->Container.nTrust; }
const char* Container_DisplayName         (HFABRIC twFabricIx) { (void) twFabricIx; return Safe (Store ()->sContainer_DisplayName); }
const char* Container_DisplayOrganization (HFABRIC twFabricIx) { (void) twFabricIx; return Safe (Store ()->sContainer_DisplayOrganization); }

const char* Signature_Algorithm      (HFABRIC twFabricIx) { (void) twFabricIx; return Safe (Store ()->Signature.sAlgorithm); }
bool        Signature_IsValid        (HFABRIC twFabricIx) { (void) twFabricIx; return Store ()->Signature.bSignatureValid; }
bool        Signature_IsChainTrusted (HFABRIC twFabricIx) { (void) twFabricIx; return Store ()->Signature.bChainTrusted; }
bool        Signature_IsChainExpired (HFABRIC twFabricIx) { (void) twFabricIx; return Store ()->Signature.bChainExpired; }

const char* Agent_Browser_Name    (HFABRIC twFabricIx) { (void) twFabricIx; return Safe (Store ()->Agent.sBrowser_Name); }
const char* Agent_Browser_Version (HFABRIC twFabricIx) { (void) twFabricIx; return Safe (Store ()->Agent.sBrowser_Version); }
const char* Agent_Engine_Name     (HFABRIC twFabricIx) { (void) twFabricIx; return Safe (Store ()->Agent.sEngine_Name); }
const char* Agent_Engine_Version  (HFABRIC twFabricIx) { (void) twFabricIx; return Safe (Store ()->Agent.sEngine_Version); }
const char* Agent_Platform        (HFABRIC twFabricIx) { (void) twFabricIx; return Safe (Store ()->Agent.sPlatform); }
const char* Agent_Language        (HFABRIC twFabricIx) { (void) twFabricIx; return Safe (Store ()->Agent.sLanguage); }

int32_t Services_Count (HFABRIC twFabricIx) { (void) twFabricIx; return Store ()->nService; }

const char* Service_Name (HFABRIC twFabricIx, int32_t nIz)
{
   const SNEEZE_SNAPSHOT* pStore  = Store ();
   const char*            sResult = "";

   (void) twFabricIx;

   if ((nIz >= 0)  &&  (nIz < pStore->nService))
   {
      sResult = Safe (pStore->aService[nIz].sName);
   }

   return sResult;
}

const char* Service_Type (HFABRIC twFabricIx, int32_t nIz)
{
   const SNEEZE_SNAPSHOT* pStore  = Store ();
   const char*            sResult = "";

   (void) twFabricIx;

   if ((nIz >= 0)  &&  (nIz < pStore->nService))
   {
      sResult = Safe (pStore->aService[nIz].sType);
   }

   return sResult;
}

const char* Service_Endpoint (HFABRIC twFabricIx, int32_t nIz)
{
   const SNEEZE_SNAPSHOT* pStore  = Store ();
   const char*            sResult = "";

   (void) twFabricIx;

   if ((nIz >= 0)  &&  (nIz < pStore->nService))
   {
      sResult = Safe (pStore->aService[nIz].sEndpoint);
   }

   return sResult;
}

int32_t Service_Modules_Count (HFABRIC twFabricIx, int32_t nIz)
{
   const SNEEZE_SNAPSHOT* pStore  = Store ();
   int32_t                nResult = 0;

   (void) twFabricIx;

   if ((nIz >= 0)  &&  (nIz < pStore->nService))
   {
      nResult = pStore->aService[nIz].nModule;
   }

   return nResult;
}

const char* Service_Module (HFABRIC twFabricIx, int32_t nIzService, int32_t nIzModule)
{
   const SNEEZE_SNAPSHOT* pStore  = Store ();
   const char*            sResult = "";

   (void) twFabricIx;

   if ((nIzService >= 0)  &&  (nIzService < pStore->nService))
   {
      const SNEEZE_SNAPSHOT_SERVICE* pService = &pStore->aService[nIzService];

      if ((nIzModule >= 0)  &&  (nIzModule < pService->nModule))
      {
         sResult = Safe (pService->asModule[nIzModule]);
      }
   }

   return sResult;
}

int32_t Modules_Count (HFABRIC twFabricIx) { (void) twFabricIx; return Store ()->nModule; }

const char* Module_Url (HFABRIC twFabricIx, int32_t nIz)
{
   const SNEEZE_SNAPSHOT* pStore  = Store ();
   const char*            sResult = "";

   (void) twFabricIx;

   if ((nIz >= 0)  &&  (nIz < pStore->nModule))
   {
      sResult = Safe (pStore->aModule[nIz].sUrl);
   }

   return sResult;
}

const char* Module_Hash (HFABRIC twFabricIx, int32_t nIz)
{
   const SNEEZE_SNAPSHOT* pStore  = Store ();
   const char*            sResult = "";

   (void) twFabricIx;

   if ((nIz >= 0)  &&  (nIz < pStore->nModule))
   {
      sResult = Safe (pStore->aModule[nIz].sHash);
   }

   return sResult;
}
