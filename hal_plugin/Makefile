BUNDLE_NAME := AkaiEiePro.driver
EXECUTABLE_NAME := AkaiEieProHAL
BUNDLE_DIR := build/$(BUNDLE_NAME)
CONTENTS_DIR := $(BUNDLE_DIR)/Contents
MACOS_DIR := $(CONTENTS_DIR)/MacOS
EXECUTABLE := $(MACOS_DIR)/$(EXECUTABLE_NAME)

SDKROOT ?= $(shell xcrun --sdk macosx --show-sdk-path)
ARCH ?= arm64
CXX := /usr/bin/clang++

SRC := AkaiEieProHAL.cpp AkaiEieUsbTransport.cpp \
	../protocol/akai_eie_protocol.cpp

CXXFLAGS := -std=c++17 -arch $(ARCH) -isysroot $(SDKROOT) \
	-mmacosx-version-min=12.0 -fvisibility=hidden -fPIC \
	-I.. -Wall -Wextra -Wpedantic
LDFLAGS := -bundle -arch $(ARCH) -isysroot $(SDKROOT) \
	-mmacosx-version-min=12.0 \
	-Wl,-exported_symbol,_AkaiEieProFactory \
	-framework CoreAudio -framework CoreFoundation -framework IOKit

.PHONY: all bundle midi sign clean

all: bundle midi

bundle: $(EXECUTABLE) $(CONTENTS_DIR)/Info.plist

midi: build/AkaiEieMidiBridge

build/AkaiEieMidiBridge: AkaiEieMidiBridge.cpp AkaiEieMidi.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) -Wno-deprecated-declarations $< \
		-framework CoreAudio -framework CoreFoundation -framework CoreMIDI -o $@

$(EXECUTABLE): $(SRC) AkaiEieMidi.hpp AkaiEieUsbTransport.hpp | $(MACOS_DIR)
	$(CXX) $(CXXFLAGS) $(SRC) $(LDFLAGS) -o $@

$(CONTENTS_DIR)/Info.plist: Info.plist | $(CONTENTS_DIR)
	cp Info.plist $@

$(MACOS_DIR):
	mkdir -p $@

$(CONTENTS_DIR):
	mkdir -p $@

sign: all
	codesign --force --sign - --timestamp=none build/AkaiEieMidiBridge
	mkdir -p $(CONTENTS_DIR)/Helpers
	cp build/AkaiEieMidiBridge $(CONTENTS_DIR)/Helpers/
	codesign --force --sign - --timestamp=none $(BUNDLE_DIR)

clean:
	rm -rf build
