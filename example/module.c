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

void Instance_Open (HFABRIC twFabricIx)
{
   HMAPOBJECT pRoot = MapObject_Physical ();
   HNODE      qwNode;

   Console_Log (twFabricIx, "hello from wasm");
   Console_Log (twFabricIx, Container_Name (twFabricIx));
   Console_Log (twFabricIx, Location_Host (twFabricIx));

   MapObject_Name      (pRoot, "Stool");
   MapObject_Reference (pRoot, "assets/Stool.glb");

   qwNode = Scene_Node_Root (twFabricIx, pRoot);

   if (Node_IsValid (qwNode))
   {
      Node_Scale (qwNode, 2.0);
   }

   MapObject_Free (pRoot);
}
