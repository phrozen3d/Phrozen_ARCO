# Reproducible build environment for the Phrozen ARCO firmware.
#
# The printer's host computer runs aarch64 Linux (Ubuntu 20.04 / glibc 2.31),
# so this image must be built for linux/arm64. On an x86_64 machine Docker
# emulates arm64 via QEMU (slower, same result):
#   docker build --platform linux/arm64 -t arco-build docker/
FROM ubuntu:20.04

ARG DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential pkg-config ca-certificates curl xz-utils git python3 \
        libpng-dev libjpeg62-dev libgpiod-dev libssl-dev libudev-dev \
        gcc-arm-none-eabi binutils-arm-none-eabi libnewlib-arm-none-eabi \
    && rm -rf /var/lib/apt/lists/*

# --- libwpa_client (wpa_supplicant control-interface library, BSD license) ---
ARG WPA_VERSION=2.9
ARG WPA_SHA256=fcbdee7b4a64bea8177973299c8c824419c413ec2e3a95db63dd6a5dc3541f17
RUN curl -fsSL -o /tmp/wpa.tar.gz https://w1.fi/releases/wpa_supplicant-${WPA_VERSION}.tar.gz \
    && echo "${WPA_SHA256}  /tmp/wpa.tar.gz" | sha256sum -c - \
    && tar -xzf /tmp/wpa.tar.gz -C /tmp \
    && cd /tmp/wpa_supplicant-${WPA_VERSION}/src \
    && gcc -O2 -fPIC -DCONFIG_CTRL_IFACE -DCONFIG_CTRL_IFACE_UNIX -I. -Iutils \
           -c common/wpa_ctrl.c utils/os_unix.c \
    && mkdir -p /opt/wpa_client/lib /opt/wpa_client/include \
    && ar rcs /opt/wpa_client/lib/libwpa_client.a wpa_ctrl.o os_unix.o \
    && cp common/wpa_ctrl.h /opt/wpa_client/include/ \
    && rm -rf /tmp/wpa*

# --- libcurl, static, HTTPS only (curl license) for ota_control ---
ARG CURL_VERSION=8.4.0
ARG CURL_SHA256=16c62a9c4af0f703d28bda6d7bbf37ba47055ad3414d70dec63e2e6336f2a82d
RUN curl -fsSL -o /tmp/curl.tar.xz https://curl.se/download/curl-${CURL_VERSION}.tar.xz \
    && echo "${CURL_SHA256}  /tmp/curl.tar.xz" | sha256sum -c - \
    && tar -xJf /tmp/curl.tar.xz -C /tmp && cd /tmp/curl-${CURL_VERSION} \
    && ./configure --prefix=/opt/curl --disable-shared --enable-static --with-openssl \
         --without-zlib --without-brotli --without-zstd --without-libidn2 --without-libpsl \
         --without-nghttp2 --without-librtmp --without-libssh2 --disable-ldap --disable-ldaps \
         --disable-rtsp --disable-dict --disable-telnet --disable-tftp --disable-pop3 \
         --disable-imap --disable-smtp --disable-gopher --disable-mqtt --disable-smb \
         --disable-manual --disable-docs \
    && make -j"$(nproc)" && make install \
    && rm -rf /tmp/curl*

WORKDIR /src
RUN git config --system --add safe.directory "*"
