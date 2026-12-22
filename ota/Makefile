# ota_control - ARCO online firmware update service
#
#   make                       # static binary in build/ota_control
#
# Needs a static libcurl built with OpenSSL (CURL_DIR, see docker/Dockerfile)
# and libssl/libcrypto static libraries (Ubuntu: libssl-dev).

CC       ?= gcc
CURL_DIR ?= /opt/curl
BUILD    ?= build

CFLAGS  ?= -O2 -g
override CFLAGS += -Isrc/api -Ithird_party/paho-mqtt -I$(CURL_DIR)/include \
           -Wno-deprecated-declarations -DOPENSSL -DPRZ_BUILD
override LDLIBS += $(CURL_DIR)/lib/libcurl.a -lssl -lcrypto -ldl -lpthread
override LDFLAGS += -static

SRCS := src/main.c $(wildcard src/api/*.c) $(wildcard third_party/paho-mqtt/*.c)
OBJS := $(patsubst %.c,$(BUILD)/%.o,$(SRCS))
BIN  := $(BUILD)/ota_control

all: $(BIN)

$(BIN): $(OBJS)
	$(CC) -o $@ $^ $(LDFLAGS) $(LDLIBS)

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILD)

.PHONY: all clean
