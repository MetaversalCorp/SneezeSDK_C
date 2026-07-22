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

// Internal snapshot plumbing. The engine pushes one immutable JSON document at
// Open; Snapshot_Load parses it once (privately) into the module's single
// snapshot store, before user code runs. Modules never call this - they read
// the parsed sections through the public Location_*/Resource_*/... getters
// declared in sneeze.h. Mirrors the private SNAPSHOT_STORE in
// sdk/rust/src/lib.rs and the typed views in sdk/rust/src/snapshot.rs.

#ifndef SNEEZE_SNAPSHOT_H
#define SNEEZE_SNAPSHOT_H

#include <stdint.h>

// Parse the (offset, size) snapshot blob in guest memory and replace the store.
// The blob is valid only for the duration of Open, so every string is copied out.
void Snapshot_Load (int32_t nOffset, int32_t nSize);

#endif // SNEEZE_SNAPSHOT_H
