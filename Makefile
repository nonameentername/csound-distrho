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
	cp distrho_plugin_info.json default.csd build/linux/debug/bin/csound-distrho.lv2 && \
		cd build/linux/debug && \
		cmake --build . --parallel && \
		rm -rf ~/.lv2/csound-distrho.lv2 && \
		cp -r bin/csound-distrho.lv2/ ~/.lv2 && \
		jalv -s https://github.com/nonameentername/csound-distrho

.PHONY: lv2
lv2:
	cp distrho_plugin_info.json default.csd build/linux/release/bin/csound-distrho.lv2 && \
		cd build/linux/release && \
		cmake --build . --parallel && \
		rm -rf ~/.lv2/csound-distrho.lv2 && \
		cp -r bin/csound-distrho.lv2/ ~/.lv2 && \
		jalv -s https://github.com/nonameentername/csound-distrho

.PHONY: vst3
vst3:
	cp distrho_plugin_info.json default.csd build/linux/debug/bin/csound-distrho.vst3/Contents/x86_64-linux && \
		cd build/linux/debug && \
		cmake --build . --parallel && \
		rm -rf ~/.vst3/csound-distrho.vst3 && \
		cp -r bin/csound-distrho.vst3/ ~/.vst3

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
