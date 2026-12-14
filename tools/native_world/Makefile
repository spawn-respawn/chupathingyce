# Run from the repository root: make -f tools/native_world/Makefile
OUT ?= build/native-world
SOURCES=tools/native_world/main.c tools/native_world/catalog.c \
          engine/assets/asset_source.c port/linux/game/content_sha256.c
HEADERS=tools/native_world/catalog.h engine/assets/asset_source.h engine/assets/content_bytes.h \
          port/linux/src/json_reader.h port/linux/game/content_sha256.h

$(OUT): $(SOURCES) $(HEADERS)
	mkdir -p $(@D)
	$(CC) -std=gnu11 -Wall -Wextra -Werror $(CFLAGS) $(SOURCES) $(LDFLAGS) -lm -o "$@"
