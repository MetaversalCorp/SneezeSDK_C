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

// A tiny, dependency-free JSON reader used to parse the Open snapshot. The Rust
// SDK uses nanoserde for this; C has no standard JSON facility, so the SDK
// carries its own minimal parser (the backend is a private detail, not part of
// the ABI). It builds an owned value tree copied out of the source text, so the
// tree outlives the transient snapshot blob.

#ifndef SNEEZE_JSON_H
#define SNEEZE_JSON_H

#include <stdint.h>
#include <stdbool.h>

enum eSNEEZE_JSON_TYPE
{
   kSNEEZE_JSON_TYPE_NULL                                =  0,
   kSNEEZE_JSON_TYPE_BOOL                                =  1,
   kSNEEZE_JSON_TYPE_NUMBER                              =  2,
   kSNEEZE_JSON_TYPE_STRING                              =  3,
   kSNEEZE_JSON_TYPE_ARRAY                               =  4,
   kSNEEZE_JSON_TYPE_OBJECT                              =  5,
};

typedef struct tagSNEEZE_JSON SNEEZE_JSON;

struct tagSNEEZE_JSON
{
   int                                                      eType;
   bool                                                     bValue;     // BOOL
   double                                                   dValue;     // NUMBER
   char*                                                    sValue;     // STRING (owned)
   char*                                                    sKey;       // member key inside an OBJECT (owned)
   SNEEZE_JSON*                                             pChild;     // first ARRAY element / OBJECT member
   SNEEZE_JSON*                                             pNext;      // next sibling
};

// Parse whole text into a value tree (NULL on malformed input). Free with
// Json_Free. Parsing is tolerant of trailing content after the root value.
SNEEZE_JSON* Json_Parse (const char* sText);
void         Json_Free  (SNEEZE_JSON* pJson);

// Navigation. Missing lookups return NULL / empty; never crash on a NULL node.
const SNEEZE_JSON* Json_Member (const SNEEZE_JSON* pJson, const char* sKey);
const SNEEZE_JSON* Json_Index  (const SNEEZE_JSON* pJson, int32_t nIz);
int32_t            Json_Length (const SNEEZE_JSON* pJson);

const char* Json_As_String (const SNEEZE_JSON* pJson);      // "" when absent / not a string
bool        Json_As_Bool   (const SNEEZE_JSON* pJson);      // false when absent / not a bool
double      Json_As_Number (const SNEEZE_JSON* pJson);      // 0 when absent / not a number

#endif // SNEEZE_JSON_H
