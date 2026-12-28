UNAME := $(shell uname)

ifeq ($(UNAME), Linux)
PLATFORM=linux
else ifeq ($(UNAME), Darwin)
PLATFORM=osx
else
PLATFORM=windows
endif

all: ubuntu mingw osxcross

format:
	clang-format -i src/*.cpp src/*.h

# distrho plugin

.PHONY: lv2-debug
lv2-debug:
	@if [ -f build/linux/debug/Makefile ]; then \
		$(MAKE) shell-ubuntu SHELL_COMMAND='cmake --build build/linux/debug --parallel $$(nproc)'; \
	else \
		$(MAKE) ubuntu-debug; \
	fi
	cp -a distrho_plugin_info.json default.csd ui build/linux/debug/bin/csound-distrho.lv2
	mkdir -p ~/.lv2
	rm -rf ~/.lv2/csound-distrho.lv2
	cp -a build/linux/debug/bin/csound-distrho.lv2 ~/.lv2/
	jalv -s https://github.com/nonameentername/csound-distrho

.PHONY: lv2
lv2:
	@if [ -f build/linux/release/Makefile ]; then \
		$(MAKE) shell-ubuntu SHELL_COMMAND='cmake --build build/linux/release --parallel $$(nproc)'; \
	else \
		$(MAKE) ubuntu-release; \
	fi
	cp -a distrho_plugin_info.json default.csd ui build/linux/release/bin/csound-distrho.lv2
	mkdir -p ~/.lv2
	rm -rf ~/.lv2/csound-distrho.lv2
	cp -a build/linux/release/bin/csound-distrho.lv2 ~/.lv2/
	jalv -s https://github.com/nonameentername/csound-distrho

.PHONY: vst3
vst3:
	@if [ -f build/linux/debug/Makefile ]; then \
		$(MAKE) shell-ubuntu SHELL_COMMAND='cmake --build build/linux/debug --parallel $$(nproc)'; \
	else \
		$(MAKE) ubuntu-debug; \
	fi
	cp -a distrho_plugin_info.json default.csd ui build/linux/debug/bin/csound-distrho.vst3/Contents/x86_64-linux
	mkdir -p ~/.vst3
	rm -rf ~/.vst3/csound-distrho.vst3
	cp -a build/linux/debug/bin/csound-distrho.vst3 ~/.vst3/

.PHONY: clap
clap:
	@if [ -f build/linux/debug/Makefile ]; then \
		$(MAKE) shell-ubuntu SHELL_COMMAND='cmake --build build/linux/debug --parallel $$(nproc)'; \
	else \
		$(MAKE) ubuntu-debug; \
	fi
	mkdir -p ~/.clap/csound-distrho
	rm -rf ~/.clap/csound-distrho/*
	cp -a build/linux/debug/bin/csound-distrho.clap build/linux/debug/bin/libcsound64.so.7.0 distrho_plugin_info.json default.csd ui ~/.clap/csound-distrho/

ifeq ($(UNAME), Windows)
    UID=1000
    GID=1000
else
    UID=`id -u`
    GID=`id -g`
endif

SHELL_COMMAND = bash

docker-ubuntu:
	docker build -t csound-distrho-ubuntu ./platform/ubuntu

shell-ubuntu: docker-ubuntu
	docker run -it --rm -v ${CURDIR}:${CURDIR} -w ${CURDIR} csound-distrho-ubuntu ${SHELL_COMMAND}

ubuntu: ubuntu-debug ubuntu-release

ubuntu-debug:
	$(MAKE) shell-ubuntu SHELL_COMMAND='./platform/ubuntu/build_debug.sh'

ubuntu-release:
	$(MAKE) shell-ubuntu SHELL_COMMAND='./platform/ubuntu/build_release.sh'

docker-osxcross:
	docker build -t csound-distrho-osxcross ./platform/osxcross

shell-osxcross: docker-osxcross
	docker run -it --rm -v ${CURDIR}:${CURDIR} -w ${CURDIR} csound-distrho-osxcross ${SHELL_COMMAND}

osxcross: osxcross-debug osxcross-release

osxcross-debug:
	$(MAKE) shell-osxcross SHELL_COMMAND='./platform/osxcross/build_debug.sh'

osxcross-release:
	$(MAKE) shell-osxcross SHELL_COMMAND='./platform/osxcross/build_release.sh'

docker-mingw:
	docker build -t csound-distrho-mingw ./platform/mingw

shell-mingw: docker-mingw
	docker run -it --rm -v ${CURDIR}:${CURDIR} -w ${CURDIR} csound-distrho-mingw ${SHELL_COMMAND}

mingw: mingw-debug mingw-release

mingw-debug:
	$(MAKE) shell-mingw SHELL_COMMAND='./platform/mingw/build_debug.sh'

mingw-release:
	$(MAKE) shell-mingw SHELL_COMMAND='./platform/mingw/build_release.sh'

clean:
	rm -rf build vcpkg_installed
