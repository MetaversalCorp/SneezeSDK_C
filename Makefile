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

CC      := emcc
# -Wno-address-of-packed-member: SNEEZE_ABI_MAPOBJECT is deliberately byte-packed
# (its layout is the wire format); unaligned field access is fine on wasm.
CFLAGS  := -std=c11 -Wall -Wno-address-of-packed-member -Os -Iinclude -Isrc -I$(SNEEZE_ABI_INCLUDE)
LDFLAGS := -sSTANDALONE_WASM -sWASM_BIGINT --no-entry -sERROR_ON_UNDEFINED_SYMBOLS=0 -sMALLOC=emmalloc

SRC := src/sneeze_ffi.c        \
       src/sneeze_json.c       \
       src/sneeze_snapshot.c   \
       src/sneeze_mapobject.c  \
       src/sneeze_objects.c    \
       src/sneeze_moment.c     \
       src/sneeze_instance.c

EXAMPLE := example/module.c
BUILD   := build
TARGET  := $(BUILD)/module.wasm

all: $(TARGET)

$(TARGET): $(SRC) $(EXAMPLE) | $(BUILD)
> $(CC) $(CFLAGS) $(LDFLAGS) $(SRC) $(EXAMPLE) -o $@

$(BUILD):
> mkdir -p $(BUILD)

clean:
> rm -rf $(BUILD)

.PHONY: all clean
