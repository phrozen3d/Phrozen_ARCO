# voronFDM - ARCO touch-screen / host application
#
#   make                 # MKS board variant (default, ARCO300 MKS RK3328)
#   make BOARD=prz       # Phrozen board variant (ARCO300 Phrozen RK3308)
#
# Needs: libpng, libjpeg, libgpiod (v1.x), pthread, libwpa_client,
# and libudev for BOARD=prz.
# WPA_DIR points at a directory with lib/libwpa_client.a (see docker/Dockerfile).

CC      ?= gcc
BOARD   ?= mks
WPA_DIR ?= /opt/wpa_client
BUILD   ?= build/$(BOARD)

ifeq ($(BOARD),prz)
  BOARD_DEF = -DMAIN_VERSION=PRZ_VERSION
  EXTRA_SRCS = src/usb/usb.c
  EXTRA_LIBS = -ludev
else ifeq ($(BOARD),mks)
  BOARD_DEF = -DMAIN_VERSION=MKS_VERSION
else
  $(error BOARD must be mks or prz)
endif

CFLAGS  ?= -O2 -g
override CFLAGS += -Isrc -Isrc/lib $(BOARD_DEF)
override LDFLAGS += -L$(WPA_DIR)/lib
override LDLIBS += $(EXTRA_LIBS) -lwpa_client -lpng -ljpeg -lgpiod -lpthread -lm

SRCS := $(wildcard src/*.c) $(EXTRA_SRCS)
OBJS := $(patsubst src/%.c,$(BUILD)/%.o,$(SRCS))
BIN  := $(BUILD)/voronFDM

all: $(BIN)

$(BIN): $(OBJS)
	$(CC) -o $@ $^ $(LDFLAGS) $(LDLIBS)

$(BUILD)/%.o: src/%.c src/Global.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf build

.PHONY: all clean
