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

// A minimal guest module: define the lifecycle hooks you need and link against
// the SDK sources. The SDK emits the seven raw ABI exports and routes them here.
// The twin of the Rust doc example in sdk/rust/src/lib.rs.

#include "sneeze.h"
#include <stdlib.h>

void Instance_Open (HOST* pHost)
{
   HMAPOBJECT pRoot = MapObject_Physical ();
   HNODE      qwNode;
   HREQUEST   pRequest;

   Console_Log (pHost, "hello from wasm");

   MapObject_Name      (pRoot, "Stool");
   MapObject_Reference (pRoot, "assets/Stool.glb");

   qwNode = Fabric_Node_Root (pHost, pRoot);

   if (Node_IsValid (qwNode))
   {
      Node_Scale_Set (qwNode, 2.0);
   }

   MapObject_Free (pRoot);

   Network_Socket_Open (pHost, "wss://echo.websocket.org");

   pRequest = Network_Request_Open (pHost, kSNEEZE_ABI_REQUEST_VERB_GET, "https://www.rp1.com");
   Request_Send (pRequest);
}

void Instance_Request (HOST* pHost, HREQUEST pRequest, bool bSuccess)
{
   if (bSuccess  &&  Request_Status (pRequest) == 200)
   {
      char* sText = Request_Text (pRequest);

      if (sText != NULL)
      {
         Console_Log (pHost, sText);
         free (sText);
      }
   }
   else
   {
      char* sError = Request_Error (pRequest);

      if (sError != NULL)
      {
         Console_Error (pHost, sError);
         free (sError);
      }
   }

   Request_Close (pRequest);
}

void Instance_Socket_Opened (HOST* pHost, HSOCKET pSocket)
{
   Socket_Send_Text (pSocket, "{\"testapi\":\"hello\"}");
}

void Instance_Socket_Received (HOST* pHost, HSOCKET pSocket, bool bBinary, int64_t nSize)
{
   char* sText = Socket_Recv_Text (pSocket);

   if (sText != NULL)
   {
      Console_Log (pHost, sText);
      free (sText);
   }
}

void Instance_Socket_Failed (HOST* pHost, HSOCKET pSocket)
{
   char* sError = Socket_Error (pSocket);

   if (sError != NULL)
   {
      Console_Error (pHost, sError);
      free (sError);
   }
}

void Instance_Socket_Closed (HOST* pHost, HSOCKET pSocket, int32_t nCode, bool bClean)
{
   Socket_Free (pSocket);
}
