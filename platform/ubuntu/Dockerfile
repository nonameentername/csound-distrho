FROM ubuntu:24.04 AS base-image

RUN apt update -y && apt install -y \
    build-essential \
    cmake \
    git \
    python3 \
    zip \
    curl \
    unzip \
    pkg-config \
    autoconf \
    libtool \
    flex \
    bison \
    ninja-build \
    libssl-dev \
    libasound2-dev \
    libcairo2-dev \
    libdbus-1-dev \
    libgl1-mesa-dev \
    libgtk-3-dev \
    libwebkit2gtk-4.1-dev \
    liblo-dev \
    libpulse-dev \
    libsdl2-dev \
    libx11-dev \
    libxcursor-dev \
    libxext-dev \
    libxrandr-dev \
    xvfb \
    && rm -rf /var/lib/apt/lists/*

RUN mkdir -p /.local /.config /.cache && chmod 777 /.local /.config /.cache
