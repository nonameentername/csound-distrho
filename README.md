csound-distrho
==============

[![builds](https://github.com/nonameentername/csound-distrho/actions/workflows/builds.yml/badge.svg)](https://github.com/nonameentername/csound-distrho/actions/workflows/builds.yml)
[![docker_builds](https://github.com/nonameentername/csound-distrho/actions/workflows/build_images.yml/badge.svg)](https://github.com/nonameentername/csound-distrho/actions/workflows/build_images.yml)

DISTRHO (DPF) audio plugin template powered by Csound for DSP and Web/WASM for UI.

How to Build
------------

This project uses docker to build the project for different platforms.
The build scripts were developed using Ubuntu (x86_64).

## Instructions

1. Install docker using apt:

```bash
sudo apt install docker.io
```

2. Add user to docker group:

```bash
sudo usermod -a -G docker $USER
```

3. Initialize git submodules:

```bash
git submodule update --init --recursive
```

4. Build project using make:

```bash
# build all platforms
make all

# build for ubuntu
make ubuntu

# build for windows
make mingw

# build for macOS
make osxcross
```
