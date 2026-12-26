// What SDL is compiled with, instead of its own SDL_build_config.h.
#ifndef game_engine_sdl_config_h_
#define game_engine_sdl_config_h_

#include <SDL3/SDL_platform_defines.h>

#ifdef SDL_PLATFORM_MACOS
#include "SDL_build_config_macos.h"
// The engine draws with SDL's GPU interface on Metal, and uses none of these.
#undef SDL_CAMERA_DRIVER_COREMEDIA
#undef SDL_HAPTIC_IOKIT
#undef SDL_VIDEO_RENDER_OGL
#undef SDL_VIDEO_RENDER_OGL_ES2
#undef SDL_VIDEO_RENDER_METAL
#undef SDL_VIDEO_RENDER_GPU
#undef SDL_VIDEO_OPENGL
#undef SDL_VIDEO_OPENGL_ES2
#undef SDL_VIDEO_OPENGL_EGL
#undef SDL_VIDEO_OPENGL_CGL
#undef SDL_VIDEO_OPENGL_GLX
#undef SDL_VIDEO_VULKAN
#undef SDL_GPU_VULKAN
#define SDL_HAPTIC_DUMMY 1
#else
#include "linux.h"
#endif

#endif
