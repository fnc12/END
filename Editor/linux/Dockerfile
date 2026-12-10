# The build and check environment of the END Editor's Linux client (Editor/linux): Ubuntu 24.04 with gtkmm-4, a
# headless X server (Xvfb) with Mesa's software OpenGL for the UI checks and screenshots. GCC 14: the core needs it (GCC
# 13, 24.04's default, rejects a nested struct's default member initializers in std::variant, map_scripts.h).
#   docker build -t end/editor-linux:24.04 Editor/linux
FROM ubuntu:24.04
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update -qq && apt-get install -y -qq --no-install-recommends \
        build-essential g++-14 cmake ninja-build pkg-config git ca-certificates python3 \
        libgtkmm-4.0-dev libepoxy-dev libglm-dev zlib1g-dev \
        xvfb xauth x11-utils x11-apps imagemagick libgl1-mesa-dri libegl1 libegl-mesa0 \
        gsettings-desktop-schemas adwaita-icon-theme fonts-cantarell fonts-dejavu-core fonts-noto-color-emoji dbus-x11 \
    && rm -rf /var/lib/apt/lists/*
ENV CC=gcc-14 CXX=g++-14
