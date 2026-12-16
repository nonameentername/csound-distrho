FROM ghcr.io/nonameentername/godot-osxcross AS base-image

RUN apt update && apt install -y \
    libssl-dev \
    libasound2-dev \
    libcairo2-dev \
    libdbus-1-dev \
    libgl1-mesa-dev \
    liblo-dev \
    libpulse-dev \
    libsdl2-dev \
    libx11-dev \
    libxcursor-dev \
    libxext-dev \
    libxrandr-dev \
    xvfb \
    wget \
    && rm -rf /var/lib/apt/lists/*

RUN mkdir -p /.local /.config /.cache && chmod 777 /.local /.config /.cache

RUN sed -i 's|18\.\* ) BRANCH=main;|18.* ) BRANCH=release/19.x;|' /osxcross/build_compiler_rt.sh
RUN sed -i '/for file in \$(ls build_\$arch1\/lib\/darwin\/); do/a\        # Skip non-library files\n        case "$file" in\n          *.a|*.dylib) ;;\n          *) continue ;;\n        esac' /osxcross/build_compiler_rt.sh

RUN /osxcross/build_compiler_rt.sh
