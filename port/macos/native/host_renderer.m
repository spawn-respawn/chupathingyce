#define _DARWIN_C_SOURCE 1
#include <sys/syslimits.h>
#ifndef NGROUPS_MAX
#define NGROUPS_MAX 16
#endif
#define CHUPA_METAL 1
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#include <SDL3/SDL.h>
#include <string.h>
#pragma GCC visibility push(hidden)
#include "../../../source/platform/metal_renderer.m"
