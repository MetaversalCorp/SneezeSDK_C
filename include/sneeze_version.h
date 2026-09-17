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
// sneeze_version.h - this SDK's own release version.
//
// Two different versions travel with a module, and they move on separate
// axes. SNEEZE_ABI_VERSION (sneeze_abi.h) versions the wire framing and is
// bumped only for a breaking change to the packet format. The macros here
// version the C binding itself and move whenever this SDK cuts a release.
//
// The VERSION file at the repository root is the human-facing source of
// truth. The numbers below mirror it, so a plain compiler invocation needs no
// configure step and no generated file - which is what keeps the bare emcc
// commands in README.md working as-is.
//
// Every macro is wrapped in #ifndef, so a build may override any of them:
//
//    emcc -DSNEEZE_SDK_VERSION_MAJOR=1 -DSNEEZE_SDK_VERSION_MINOR=2 ...
//
// A `make` build does exactly that: it reads VERSION and passes the three
// numbers through, so it matches the file even if the defaults below have
// drifted.
//
// SNEEZE_SDK_VERSION_STRING is derived from the three numbers, so overriding
// them updates the string too. Override the string on its own only when you
// need a label the numbers cannot spell (a "1.2.0-rc1" say); the numeric
// macros then keep whatever values they already had.
// ===========================================================================

#ifndef SNEEZE_VERSION_H
#define SNEEZE_VERSION_H

#ifndef SNEEZE_SDK_VERSION_MAJOR
#define SNEEZE_SDK_VERSION_MAJOR   0
#endif

#ifndef SNEEZE_SDK_VERSION_MINOR
#define SNEEZE_SDK_VERSION_MINOR   2
#endif

#ifndef SNEEZE_SDK_VERSION_PATCH
#define SNEEZE_SDK_VERSION_PATCH   0
#endif

// Two-step stringification: the outer macro expands its argument, the inner
// one turns the expansion into a literal. A single step would stringify the
// macro's name instead of its value.
#define SNEEZE_SDK_VERSION_STR_(x)   #x
#define SNEEZE_SDK_VERSION_STR(x)    SNEEZE_SDK_VERSION_STR_(x)

#ifndef SNEEZE_SDK_VERSION_STRING
#define SNEEZE_SDK_VERSION_STRING                                \
        SNEEZE_SDK_VERSION_STR (SNEEZE_SDK_VERSION_MAJOR)  "."   \
        SNEEZE_SDK_VERSION_STR (SNEEZE_SDK_VERSION_MINOR)  "."   \
        SNEEZE_SDK_VERSION_STR (SNEEZE_SDK_VERSION_PATCH)
#endif

#endif // SNEEZE_VERSION_H
