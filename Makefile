# Build the Sneeze C SDK example into a guest WASM module with Emscripten.
#
# Requires an activated emsdk (emcc on PATH). The canonical ABI header
# (sneeze_abi.h) lives in the parent SneezeSDK repo; point SNEEZE_ABI_INCLUDE at
# it (default assumes this repo sits beside include/, i.e. as a SneezeSDK
# submodule):
#
#    make SNEEZE_ABI_INCLUDE=/path/to/SneezeSDK/include
#
# The result imports exactly one symbol (Sneeze.Call) and exports the seven ABI
# symbols (Alloc/Free/Notify/Init/Open/Close/Shutdown). Verify with:
#
#    wasm-objdump -x build/module.wasm

# Recipe lines are prefixed with '>' instead of a tab (no tabs, per house style).
.RECIPEPREFIX := >

SNEEZE_ABI_INCLUDE ?= ../include

# The VERSION file is the source of truth for the SDK's release version. Pass it
# through as -D overrides so a make build carries exactly what the file says,
# even if the defaults in include/sneeze_version.h have drifted from it. A bare
# emcc build (see README.md) has no such step and falls back to those defaults,
# which is why the two are kept in sync.
#
# tr strips both line-ending bytes: $(shell) drops a trailing \n on its own, but
# make's $(strip) treats \r as ordinary text, so a CRLF-checked-out VERSION would
# otherwise smuggle a carriage return into the last -D.
SDK_VERSION       := $(strip $(shell tr -d '\r\n' < VERSION))
SDK_VERSION_MAJOR := $(word 1,$(subst ., ,$(SDK_VERSION)))
SDK_VERSION_MINOR := $(word 2,$(subst ., ,$(SDK_VERSION)))
SDK_VERSION_PATCH := $(word 3,$(subst ., ,$(SDK_VERSION)))

VERSION_FLAGS := -DSNEEZE_SDK_VERSION_MAJOR=$(SDK_VERSION_MAJOR) \
                 -DSNEEZE_SDK_VERSION_MINOR=$(SDK_VERSION_MINOR) \
                 -DSNEEZE_SDK_VERSION_PATCH=$(SDK_VERSION_PATCH)

CC      := emcc
# -Wno-address-of-packed-member: SNEEZE_ABI_MAPOBJECT is deliberately byte-packed
# (its layout is the wire format); unaligned field access is fine on wasm.
CFLAGS  := -std=c11 -Wall -Wno-address-of-packed-member -Os -Iinclude -Isrc -I$(SNEEZE_ABI_INCLUDE) $(VERSION_FLAGS)
LDFLAGS := -sSTANDALONE_WASM -sWASM_BIGINT --no-entry -sERROR_ON_UNDEFINED_SYMBOLS=0 -sMALLOC=emmalloc

SRC := src/sneeze_ffi.c        \
       src/sneeze_json.c       \
       src/sneeze_snapshot.c   \
       src/sneeze_mapobject.c  \
       src/sneeze_objects.c    \
       src/sneeze_moment.c     \
       src/sneeze_instance.c

EXAMPLE := examples/cstool/src/module.c
BUILD   := build
TARGET  := $(BUILD)/module.wasm

all: $(TARGET)

$(TARGET): $(SRC) $(EXAMPLE) | $(BUILD)
> $(CC) $(CFLAGS) $(LDFLAGS) $(SRC) $(EXAMPLE) -o $@

$(BUILD):
> mkdir -p $(BUILD)

clean:
> rm -rf $(BUILD)

version:
> @echo $(SDK_VERSION)

.PHONY: all clean version
