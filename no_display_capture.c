#include <CoreGraphics/CoreGraphics.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define DYLD_INTERPOSE(_replacement, _replacee) \
  __attribute__((used)) static struct { const void *replacement; const void *replacee; } \
  _interpose_##_replacee __attribute__((section("__DATA,__interpose"))) = { \
    (const void *)(unsigned long)&_replacement, \
    (const void *)(unsigned long)&_replacee \
  };

static int g_debug = 0;

__attribute__((constructor))
static void no_display_capture_init(void) {
    const char *env = getenv("NO_DISPLAY_CAPTURE_DEBUG");
    if (env && env[0] != '\0' && strcmp(env, "0") != 0) {
        g_debug = 1;
        fprintf(stderr, "[no_display_capture] loaded pid=%d\n", getpid());
    }
}

static CGError my_CGCaptureAllDisplays(void) {
    if (g_debug) {
        fprintf(stderr, "[no_display_capture] blocked CGCaptureAllDisplays()\n");
    }
    return kCGErrorSuccess;
}

static CGError my_CGCaptureAllDisplaysWithOptions(CGCaptureOptions options) {
    (void)options;
    if (g_debug) {
        fprintf(stderr, "[no_display_capture] blocked CGCaptureAllDisplaysWithOptions()\n");
    }
    return kCGErrorSuccess;
}

static CGError my_CGDisplayCapture(CGDirectDisplayID display) {
    (void)display;
    if (g_debug) {
        fprintf(stderr, "[no_display_capture] blocked CGDisplayCapture()\n");
    }
    return kCGErrorSuccess;
}

static CGError my_CGDisplayCaptureWithOptions(CGDirectDisplayID display, CGCaptureOptions options) {
    (void)display;
    (void)options;
    if (g_debug) {
        fprintf(stderr, "[no_display_capture] blocked CGDisplayCaptureWithOptions()\n");
    }
    return kCGErrorSuccess;
}

static CGError my_CGReleaseAllDisplays(void) {
    return kCGErrorSuccess;
}

static CGError my_CGDisplayRelease(CGDirectDisplayID display) {
    (void)display;
    return kCGErrorSuccess;
}

static CGError my_CGDisplaySetDisplayMode(CGDirectDisplayID display, CGDisplayModeRef mode, CFDictionaryRef options) {
    (void)display;
    (void)mode;
    (void)options;
    if (g_debug) {
        fprintf(stderr, "[no_display_capture] blocked CGDisplaySetDisplayMode()\n");
    }
    return kCGErrorSuccess;
}

static void my_CGRestorePermanentDisplayConfiguration(void) {
}

static CGWindowLevel my_CGShieldingWindowLevel(void) {
    /*
     * winemac.so computes `CGShieldingWindowLevel() + 1` for fullscreen windows
     * when it believes displays are captured. Returning `kCGMainMenuWindowLevel + 1`
     * (25) makes winemac place the window at level 26 (matching its own uncaptured
     * fullscreen level 0x1a): above the menu bar (24) and Dock (20), below Cmd+Tab
     * and Spotlight.
     */
    return kCGMainMenuWindowLevel + 1;
}

DYLD_INTERPOSE(my_CGCaptureAllDisplays, CGCaptureAllDisplays)
DYLD_INTERPOSE(my_CGCaptureAllDisplaysWithOptions, CGCaptureAllDisplaysWithOptions)
DYLD_INTERPOSE(my_CGDisplayCapture, CGDisplayCapture)
DYLD_INTERPOSE(my_CGDisplayCaptureWithOptions, CGDisplayCaptureWithOptions)
DYLD_INTERPOSE(my_CGReleaseAllDisplays, CGReleaseAllDisplays)
DYLD_INTERPOSE(my_CGDisplayRelease, CGDisplayRelease)
DYLD_INTERPOSE(my_CGDisplaySetDisplayMode, CGDisplaySetDisplayMode)
DYLD_INTERPOSE(my_CGRestorePermanentDisplayConfiguration, CGRestorePermanentDisplayConfiguration)
DYLD_INTERPOSE(my_CGShieldingWindowLevel, CGShieldingWindowLevel)
