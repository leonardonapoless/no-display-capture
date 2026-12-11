CC := clang
CFLAGS := -std=c11 -O2 -Wall -Wextra -Werror
ARCHS := -arch x86_64 -arch arm64

BUILD_DIR := build
PLUGINS_DIR := $(HOME)/Library/Application Support/notproton/plugins

NDC_SRC := no_display_capture.c
NDC_CONF := no_display_capture.conf
NDC_DYLIB := $(BUILD_DIR)/no_display_capture.dylib

.PHONY: all build install uninstall test clean

all: build

build: $(NDC_DYLIB)

$(NDC_DYLIB): $(NDC_SRC)
	@mkdir -p "$(BUILD_DIR)"
	$(CC) -dynamiclib $(ARCHS) $(CFLAGS) -framework CoreGraphics -o "$@" "$<"
	codesign -f -s - "$@"

install: build
	mkdir -p "$(PLUGINS_DIR)"
	cp -f "$(NDC_DYLIB)" "$(PLUGINS_DIR)/no_display_capture.dylib"
	cp -f "$(NDC_CONF)" "$(PLUGINS_DIR)/no_display_capture.conf"
	@echo "Installed to $(PLUGINS_DIR)"

uninstall:
	rm -f "$(PLUGINS_DIR)/no_display_capture.dylib" "$(PLUGINS_DIR)/no_display_capture.conf"
	@echo "Removed from $(PLUGINS_DIR)"

test: build
	@tmp_c="$$(mktemp /tmp/ndc_test.XXXXXX.c)"; \
	tmp_bin="$$(mktemp /tmp/ndc_test.XXXXXX)"; \
	printf '%s\n' \
		'#include <CoreGraphics/CoreGraphics.h>' \
		'#include <stdio.h>' \
		'int main(void) {' \
		'  CGError err = CGCaptureAllDisplays();' \
		'  boolean_t cap = CGDisplayIsCaptured(CGMainDisplayID());' \
		'  CGWindowLevel lvl = CGShieldingWindowLevel();' \
		'  printf("err=%d captured=%d level=%d menu=%d\n", (int)err, (int)cap, (int)lvl, (int)kCGMainMenuWindowLevel);' \
		'  return (err == kCGErrorSuccess && cap == 0 && lvl == (kCGMainMenuWindowLevel + 1)) ? 0 : 1;' \
		'}' > "$$tmp_c"; \
	$(CC) -arch x86_64 -O2 -Wno-deprecated-declarations -framework CoreGraphics -o "$$tmp_bin" "$$tmp_c" && \
	DYLD_INSERT_LIBRARIES="$(CURDIR)/$(NDC_DYLIB)" NO_DISPLAY_CAPTURE_DEBUG=1 "$$tmp_bin"; \
	rc=$$?; \
	rm -f "$$tmp_c" "$$tmp_bin"; \
	exit $$rc

clean:
	rm -rf "$(BUILD_DIR)"
