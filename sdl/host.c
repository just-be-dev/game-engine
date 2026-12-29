#include "host.h"
#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stddef.h>
#include <time.h>
#ifdef __APPLE__
#include <CoreGraphics/CoreGraphics.h>
#include <objc/message.h>
#include <objc/runtime.h>
#endif
#include "SDL/src/render/SDL_render_debug_font.h"
#include "spots_shaders.h"

#define PICTURES 256
#define SOUNDS 256
#define VOICES 32
#define KEYS 64

typedef struct {
    SDL_GPUTexture *texture;
    uint32_t width, height;
    float across, down;
} Picture;

typedef struct {
    SDL_AudioSpec spec;
    uint8_t *data;
    uint32_t length;
} Sample;

// As the shaders have it.
typedef struct {
    float view[4], shape[2], pixels;
    int32_t kind;
    float cells[2], unused[2];
} Uniforms;

static struct {
    SDL_Window *window;
    SDL_GPUDevice *device;
    SDL_GPUGraphicsPipeline *pipeline;
    SDL_GPUTextureFormat format;
    SDL_GPUSampler *sampler;
    SDL_GPUBuffer *buffer;
    SDL_GPUTransferBuffer *transfer;
    uint32_t room;
    // Where a frame goes that is to be looked at.
    SDL_GPUTexture *target;
    SDL_Surface *seen;
    uint32_t width, height;
    Picture pictures[PICTURES];
    int32_t picture_count;
    SDL_AudioDeviceID audio;
    SDL_AudioStream *voices[VOICES];
    uint32_t next_voice;
    Sample sounds[SOUNDS];
    int32_t sound_count;
    SDL_Gamepad *pad;
    uint32_t pressed[KEYS];
    uint32_t pressed_count;
    uint32_t clicked;
} host;

const char *host_error(void) { return SDL_GetError(); }

static SDL_GPUShader *shader(bool vertex) {
    SDL_GPUShaderCreateInfo info = {
        .stage = vertex ? SDL_GPU_SHADERSTAGE_VERTEX : SDL_GPU_SHADERSTAGE_FRAGMENT,
        .num_uniform_buffers = 1,
        .num_samplers = vertex ? 0 : 1,
    };
    if (SDL_GetGPUShaderFormats(host.device) & SDL_GPU_SHADERFORMAT_MSL) {
        info.format = SDL_GPU_SHADERFORMAT_MSL;
        info.code = (const uint8_t *)spots_metal;
        info.code_size = sizeof spots_metal;
        info.entrypoint = vertex ? "spots_vertex" : "spots_fragment";
    } else {
        info.format = SDL_GPU_SHADERFORMAT_SPIRV;
        info.code = (const uint8_t *)(vertex ? spots_vertex_spirv : spots_fragment_spirv);
        info.code_size = vertex ? sizeof spots_vertex_spirv : sizeof spots_fragment_spirv;
        info.entrypoint = "main";
    }
    return SDL_CreateGPUShader(host.device, &info);
}

static bool make_pipeline(void) {
    SDL_GPUShader *vertex = shader(true), *fragment = shader(false);
    if (!vertex || !fragment) return false;
    const SDL_GPUVertexBufferDescription buffer = {.pitch = sizeof(HostSpot), .input_rate = SDL_GPU_VERTEXINPUTRATE_INSTANCE};
    const SDL_GPUVertexAttribute attributes[] = {
        {.location = 0, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, .offset = offsetof(HostSpot, x)},
        {.location = 1, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT, .offset = offsetof(HostSpot, size)},
        {.location = 2, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT, .offset = offsetof(HostSpot, angle)},
        {.location = 3, .format = SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, .offset = offsetof(HostSpot, red)},
        {.location = 4, .format = SDL_GPU_VERTEXELEMENTFORMAT_UINT, .offset = offsetof(HostSpot, cell)},
    };
    const SDL_GPUColorTargetDescription target = {
        .format = host.format,
        .blend_state = {
            .enable_blend = true,
            .src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA,
            .dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
            .color_blend_op = SDL_GPU_BLENDOP_ADD,
            .src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
            .dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
            .alpha_blend_op = SDL_GPU_BLENDOP_ADD,
        },
    };
    const SDL_GPUGraphicsPipelineCreateInfo info = {
        .vertex_shader = vertex,
        .fragment_shader = fragment,
        .vertex_input_state = {.vertex_buffer_descriptions = &buffer, .num_vertex_buffers = 1, .vertex_attributes = attributes, .num_vertex_attributes = 5},
        .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
        .target_info = {.color_target_descriptions = &target, .num_color_targets = 1},
    };
    host.pipeline = SDL_CreateGPUGraphicsPipeline(host.device, &info);
    SDL_ReleaseGPUShader(host.device, vertex);
    SDL_ReleaseGPUShader(host.device, fragment);
    return host.pipeline;
}

// Bring the pixels to the graphics card. Nothing waits for it.
static bool upload_picture(const uint8_t *pixels, uint32_t pitch, uint32_t cell, Picture *p) {
    const uint32_t row = p->width * 4;
    const SDL_GPUTextureCreateInfo info = {
        .type = SDL_GPU_TEXTURETYPE_2D,
        .format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
        .usage = SDL_GPU_TEXTUREUSAGE_SAMPLER,
        .width = p->width, .height = p->height, .layer_count_or_depth = 1, .num_levels = 1,
    };
    const SDL_GPUTransferBufferCreateInfo way = {.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = row * p->height};
    p->texture = SDL_CreateGPUTexture(host.device, &info);
    SDL_GPUTransferBuffer *transfer = SDL_CreateGPUTransferBuffer(host.device, &way);
    uint8_t *to = transfer ? SDL_MapGPUTransferBuffer(host.device, transfer, false) : NULL;
    if (!p->texture || !to) return false;
    for (uint32_t y = 0; y < p->height; y++) SDL_memcpy(to + y * row, pixels + y * pitch, row);
    SDL_UnmapGPUTransferBuffer(host.device, transfer);
    SDL_GPUCommandBuffer *commands = SDL_AcquireGPUCommandBuffer(host.device);
    if (!commands) return false;
    SDL_GPUCopyPass *pass = SDL_BeginGPUCopyPass(commands);
    const SDL_GPUTextureTransferInfo from = {.transfer_buffer = transfer};
    const SDL_GPUTextureRegion region = {.texture = p->texture, .w = p->width, .h = p->height, .d = 1};
    SDL_UploadToGPUTexture(pass, &from, &region, false);
    SDL_EndGPUCopyPass(pass);
    SDL_ReleaseGPUTransferBuffer(host.device, transfer);
    p->across = cell ? (float)(p->width / cell) : 1;
    p->down = cell ? (float)(p->height / cell) : 1;
    return SDL_SubmitGPUCommandBuffer(commands);
}

static int32_t add_picture(const uint8_t *pixels, uint32_t width, uint32_t height, uint32_t pitch, uint32_t cell) {
    if (host.picture_count == PICTURES) return SDL_SetError("no room for more than %d pictures", PICTURES), -1;
    Picture *p = &host.pictures[host.picture_count];
    *p = (Picture){.width = width, .height = height};
    if (!upload_picture(pixels, pitch, cell, p)) return -1;
    return host.picture_count++;
}

int32_t host_picture(const char *path, uint32_t cell, uint32_t size[2]) {
    SDL_Surface *read = SDL_LoadPNG(path);
    SDL_Surface *s = read ? SDL_ConvertSurface(read, SDL_PIXELFORMAT_RGBA32) : NULL;
    SDL_DestroySurface(read);
    if (!s) return -1;
    const int32_t n = add_picture(s->pixels, s->w, s->h, s->pitch, cell);
    size[0] = s->w;
    size[1] = s->h;
    SDL_DestroySurface(s);
    return n;
}

int32_t host_letters(void) {
    static uint32_t pixels[48][128];
    for (int c = '!'; c <= '~'; c++) {
        const uint8_t *rows = &SDL_RenderDebugTextFontData[(c - '!') * 8];
        for (int y = 0; y < 8; y++)
            for (int x = 0; x < 8; x++)
                if (rows[y] & (1 << x)) pixels[(c - ' ') / 16 * 8 + y][(c - ' ') % 16 * 8 + x] = 0xFFFFFFFF;
    }
    return add_picture((const uint8_t *)pixels, 128, 48, sizeof pixels[0], 8);
}

static void make_target(uint32_t width, uint32_t height) {
    if (host.target && host.width == width && host.height == height) return;
    if (host.target) SDL_ReleaseGPUTexture(host.device, host.target);
    const SDL_GPUTextureCreateInfo info = {
        .type = SDL_GPU_TEXTURETYPE_2D,
        .format = host.format,
        .usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET,
        .width = width, .height = height, .layer_count_or_depth = 1, .num_levels = 1,
    };
    host.target = SDL_CreateGPUTexture(host.device, &info);
    host.width = width;
    host.height = height;
}

// A Mac makes the short sleeps of a program much longer when it thinks that nobody looks at it. A game would stutter.
static void stay_awake(void) {
#ifdef __APPLE__
    static id activity;
    if (activity) return;
    // Started by the user, and in need of exact timers. The screen may still turn off.
    const unsigned long long options = (0x00FFFFFFULL & ~(1ULL << 20)) | 0xFF00000000ULL;
    id info = ((id (*)(Class, SEL))objc_msgSend)(objc_getClass("NSProcessInfo"), sel_registerName("processInfo"));
    id why = ((id (*)(Class, SEL, const char *))objc_msgSend)(objc_getClass("NSString"), sel_registerName("stringWithUTF8String:"), "A game is on");
    activity = ((id (*)(id, SEL, unsigned long long, id))objc_msgSend)(info, sel_registerName("beginActivityWithOptions:reason:"), options, why);
    ((id (*)(id, SEL))objc_msgSend)(activity, sel_registerName("retain"));
#endif
}

uint32_t host_open(uint32_t width, uint32_t height, const char *title, bool shown) {
    SDL_SetMainReady();
    SDL_SetAppMetadata(title, NULL, NULL);
    // Without this, a window that's opened from a terminal can stay behind the others on a Mac.
    SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, shown ? "0" : "1");
#ifdef SDL_PLATFORM_LINUX
    // This works without a screen, too.
    if (!shown) SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
#endif
    if (!SDL_Init(SDL_INIT_VIDEO | (shown ? SDL_INIT_GAMEPAD : 0))) return 0;
    if (shown) stay_awake();
    host.device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_SPIRV, false, NULL);
    if (!host.device) return 0;
    uint32_t there = 1;
    host.format = SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;
    if (shown) {
        host.window = SDL_CreateWindow(title, (int)width, (int)height, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
        if (!host.window || !SDL_ClaimWindowForGPUDevice(host.device, host.window)) return 0;
        SDL_SetWindowMinimumSize(host.window, 320, 240);
        host.format = SDL_GetGPUSwapchainTextureFormat(host.device, host.window);
        there |= 2;
    } else make_target(width, height);
    const SDL_GPUSamplerCreateInfo nearest = {0};
    host.sampler = SDL_CreateGPUSampler(host.device, &nearest);
    if (!host.sampler || !make_pipeline()) return 0;
    if (shown && SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        host.audio = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, NULL);
        for (int i = 0; host.audio && i < VOICES; i++) {
            const SDL_AudioSpec any = {SDL_AUDIO_F32, 1, 44100};
            host.voices[i] = SDL_CreateAudioStream(&any, NULL);
            SDL_BindAudioStream(host.audio, host.voices[i]);
        }
        if (host.audio) there |= 4;
    }
    return there;
}

void host_close(void) {
    for (int i = 0; i < VOICES; i++) SDL_DestroyAudioStream(host.voices[i]);
    if (host.audio) SDL_CloseAudioDevice(host.audio);
    for (int i = 0; i < host.sound_count; i++) SDL_free(host.sounds[i].data);
    if (host.pad) SDL_CloseGamepad(host.pad);
    SDL_DestroySurface(host.seen);
    if (host.device) {
        SDL_WaitForGPUIdle(host.device);
        for (int i = 0; i < host.picture_count; i++) SDL_ReleaseGPUTexture(host.device, host.pictures[i].texture);
        SDL_ReleaseGPUTexture(host.device, host.target);
        SDL_ReleaseGPUBuffer(host.device, host.buffer);
        SDL_ReleaseGPUTransferBuffer(host.device, host.transfer);
        SDL_ReleaseGPUSampler(host.device, host.sampler);
        SDL_ReleaseGPUGraphicsPipeline(host.device, host.pipeline);
        if (host.window) SDL_ReleaseWindowFromGPUDevice(host.device, host.window);
        SDL_DestroyGPUDevice(host.device);
    }
    SDL_DestroyWindow(host.window);
    SDL_zero(host);
    SDL_Quit();
}

void host_size(float size[3]) {
    int w = (int)host.width, h = (int)host.height;
    if (host.window) SDL_GetWindowSize(host.window, &w, &h);
    size[0] = (float)w;
    size[1] = (float)h;
    size[2] = host.window ? SDL_GetWindowPixelDensity(host.window) : 1;
}

bool host_look(void) {
    SDL_Event e;
    bool on = true;
    host.pressed_count = 0;
    host.clicked = 0;
    while (SDL_PollEvent(&e)) switch (e.type) {
        case SDL_EVENT_QUIT: on = false; break;
        case SDL_EVENT_KEY_DOWN:
            // What is held with Command or Control is for the system.
            if (!e.key.repeat && !(e.key.mod & (SDL_KMOD_GUI | SDL_KMOD_CTRL)) && host.pressed_count < KEYS) host.pressed[host.pressed_count++] = e.key.scancode;
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            if (e.button.button == SDL_BUTTON_LEFT) host.clicked |= 1;
            if (e.button.button == SDL_BUTTON_RIGHT) host.clicked |= 2;
            break;
        case SDL_EVENT_GAMEPAD_ADDED:
            if (!host.pad) host.pad = SDL_OpenGamepad(e.gdevice.which);
            break;
        case SDL_EVENT_GAMEPAD_REMOVED:
            if (host.pad && SDL_GetGamepadID(host.pad) == e.gdevice.which) {
                SDL_CloseGamepad(host.pad);
                host.pad = NULL;
            }
            break;
    }
    return on;
}

uint32_t host_pressed(void) { return host.pressed_count ? host.pressed[--host.pressed_count] : 0; }

bool host_held(uint32_t key) {
    int count;
    const bool *held = SDL_GetKeyboardState(&count);
    return key < (uint32_t)count && held[key] && !(SDL_GetModState() & (SDL_KMOD_GUI | SDL_KMOD_CTRL));
}

bool host_pad(float stick[2], uint32_t *buttons) {
    if (!host.pad) return false;
    stick[0] = SDL_GetGamepadAxis(host.pad, SDL_GAMEPAD_AXIS_LEFTX) / 32767.0f;
    stick[1] = SDL_GetGamepadAxis(host.pad, SDL_GAMEPAD_AXIS_LEFTY) / 32767.0f;
    *buttons = 0;
    for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT && i < 32; i++) if (SDL_GetGamepadButton(host.pad, i)) *buttons |= 1u << i;
    return true;
}

static bool upload_spots(SDL_GPUCommandBuffer *commands, const HostSpot *spots, uint32_t count) {
    if (count > host.room) {
        SDL_ReleaseGPUBuffer(host.device, host.buffer);
        SDL_ReleaseGPUTransferBuffer(host.device, host.transfer);
        host.room = count + count / 4 + 1024;
        const SDL_GPUBufferCreateInfo info = {.usage = SDL_GPU_BUFFERUSAGE_VERTEX, .size = host.room * (uint32_t)sizeof *spots};
        const SDL_GPUTransferBufferCreateInfo way = {.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = info.size};
        host.buffer = SDL_CreateGPUBuffer(host.device, &info);
        host.transfer = SDL_CreateGPUTransferBuffer(host.device, &way);
        if (!host.buffer || !host.transfer) return host.room = 0, false;
    }
    if (!count) return true;
    // While the graphics card still reads the last frame's, SDL gives another one.
    void *to = SDL_MapGPUTransferBuffer(host.device, host.transfer, true);
    if (!to) return false;
    SDL_memcpy(to, spots, count * sizeof *spots);
    SDL_UnmapGPUTransferBuffer(host.device, host.transfer);
    SDL_GPUCopyPass *pass = SDL_BeginGPUCopyPass(commands);
    const SDL_GPUTransferBufferLocation from = {.transfer_buffer = host.transfer};
    const SDL_GPUBufferRegion region = {.buffer = host.buffer, .size = count * (uint32_t)sizeof *spots};
    SDL_UploadToGPUBuffer(pass, &from, &region, true);
    SDL_EndGPUCopyPass(pass);
    return true;
}

static void draw_runs(SDL_GPUCommandBuffer *commands, SDL_GPUTexture *target, uint32_t width, const HostRun *runs, uint32_t count, const float ground[3]) {
    const SDL_GPUColorTargetInfo info = {
        .texture = target,
        .clear_color = {ground[0], ground[1], ground[2], 1},
        .load_op = SDL_GPU_LOADOP_CLEAR,
        .store_op = SDL_GPU_STOREOP_STORE,
    };
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(commands, &info, 1, NULL);
    SDL_BindGPUGraphicsPipeline(pass, host.pipeline);
    const SDL_GPUBufferBinding buffer = {.buffer = host.buffer};
    SDL_BindGPUVertexBuffers(pass, 0, &buffer, 1);
    float size[3];
    host_size(size);
    for (uint32_t i = 0; i < count; i++) {
        const HostRun *r = &runs[i];
        // Boxes and dots have to have some picture as well.
        const Picture *p = &host.pictures[r->picture < 0 || r->picture >= host.picture_count ? 0 : r->picture];
        if (!r->count || !p->texture) continue;
        const float w = p->width / p->across, h = p->height / p->down, longer = w > h ? w : h;
        Uniforms u = {
            .view = {2 * r->scale / size[0], -2 * r->scale / size[1], 2 * r->left / size[0] - 1, 1 - 2 * r->top / size[1]},
            .shape = {1, 1},
            .pixels = r->scale * width / size[0],
            .kind = r->picture == HOST_DOTS ? 0 : r->picture < 0 ? 1 : 2,
            .cells = {p->across, p->down},
        };
        if (u.kind == 1) u.shape[0] = r->wide, u.shape[1] = r->high;
        if (u.kind == 2) u.shape[0] = w / longer, u.shape[1] = h / longer;
        const int32_t kind[4] = {u.kind};
        const SDL_GPUTextureSamplerBinding binding = {.texture = p->texture, .sampler = host.sampler};
        SDL_BindGPUFragmentSamplers(pass, 0, &binding, 1);
        SDL_PushGPUVertexUniformData(commands, 0, &u, sizeof u);
        SDL_PushGPUFragmentUniformData(commands, 0, kind, sizeof kind);
        SDL_DrawGPUPrimitives(pass, 6, r->count, 0, r->first);
    }
    SDL_EndGPURenderPass(pass);
}

// Keep what is in the target, once the graphics card is done with it.
static bool fetch(SDL_GPUCommandBuffer *commands) {
    const SDL_GPUTransferBufferCreateInfo way = {.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, .size = host.width * host.height * 4};
    SDL_GPUTransferBuffer *transfer = SDL_CreateGPUTransferBuffer(host.device, &way);
    SDL_GPUCopyPass *pass = SDL_BeginGPUCopyPass(commands);
    const SDL_GPUTextureRegion region = {.texture = host.target, .w = host.width, .h = host.height, .d = 1};
    const SDL_GPUTextureTransferInfo to = {.transfer_buffer = transfer};
    SDL_DownloadFromGPUTexture(pass, &region, &to);
    SDL_EndGPUCopyPass(pass);
    SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(commands);
    bool ok = fence && SDL_WaitForGPUFences(host.device, true, &fence, 1);
    if (fence) SDL_ReleaseGPUFence(host.device, fence);
    const void *from = ok ? SDL_MapGPUTransferBuffer(host.device, transfer, false) : NULL;
    if (from) {
        const bool bgra = host.format == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;
        SDL_DestroySurface(host.seen);
        host.seen = SDL_CreateSurface((int)host.width, (int)host.height, bgra ? SDL_PIXELFORMAT_BGRX32 : SDL_PIXELFORMAT_RGBX32);
        if (host.seen) for (uint32_t y = 0; y < host.height; y++) SDL_memcpy((uint8_t *)host.seen->pixels + y * host.seen->pitch, (const uint8_t *)from + y * host.width * 4, host.width * 4);
        SDL_UnmapGPUTransferBuffer(host.device, transfer);
    }
    SDL_ReleaseGPUTransferBuffer(host.device, transfer);
    return from;
}

bool host_draw(const HostSpot *spots, uint32_t spot_count, const HostRun *runs, uint32_t run_count, const float ground[3], bool finish) {
    SDL_GPUCommandBuffer *commands = SDL_AcquireGPUCommandBuffer(host.device);
    if (!commands) return false;
    if (finish || !host.window) {
        float size[3];
        host_size(size);
        make_target((uint32_t)(size[0] * size[2]), (uint32_t)(size[1] * size[2]));
        if (!host.target || !upload_spots(commands, spots, spot_count)) return SDL_CancelGPUCommandBuffer(commands), false;
        draw_runs(commands, host.target, host.width, runs, run_count, ground);
        return fetch(commands);
    }
    SDL_GPUTexture *screen = NULL;
    uint32_t width, height;
    if (!SDL_WaitAndAcquireGPUSwapchainTexture(commands, host.window, &screen, &width, &height)) return SDL_CancelGPUCommandBuffer(commands), false;
    // There's none while the window can't be seen.
    if (screen && upload_spots(commands, spots, spot_count)) draw_runs(commands, screen, width, runs, run_count, ground);
    return SDL_SubmitGPUCommandBuffer(commands) && screen;
}

uint32_t host_pixel(uint32_t x, uint32_t y) {
    uint8_t r = 0, g = 0, b = 0, a = 0;
    if (host.seen) SDL_ReadSurfacePixel(host.seen, (int)x, (int)y, &r, &g, &b, &a);
    return (uint32_t)r << 16 | (uint32_t)g << 8 | b;
}

bool host_save(const char *path) { return host.seen && SDL_SavePNG(host.seen, path); }

int32_t host_sound(const char *path) {
    if (host.sound_count == SOUNDS) return SDL_SetError("no room for more than %d sounds", SOUNDS), -1;
    Sample *s = &host.sounds[host.sound_count];
    return SDL_LoadWAV(path, &s->spec, &s->data, &s->length) ? host.sound_count++ : -1;
}

void host_play(int32_t sound, float volume, float pitch) {
    if (!host.audio || sound < 0 || sound >= host.sound_count) return;
    // One that is silent, or the one that has played the longest.
    uint32_t at = host.next_voice;
    for (uint32_t i = 0; i < VOICES; i++) if (!SDL_GetAudioStreamAvailable(host.voices[(host.next_voice + i) % VOICES])) {
        at = (host.next_voice + i) % VOICES;
        break;
    }
    host.next_voice = (at + 1) % VOICES;
    SDL_AudioStream *v = host.voices[at];
    const Sample *s = &host.sounds[sound];
    SDL_ClearAudioStream(v);
    SDL_SetAudioStreamFormat(v, &s->spec, NULL);
    SDL_SetAudioStreamGain(v, SDL_clamp(volume, 0.0f, 4.0f));
    SDL_SetAudioStreamFrequencyRatio(v, SDL_clamp(pitch, 0.01f, 100.0f));
    SDL_PutAudioStreamData(v, s->data, (int)s->length);
    SDL_FlushAudioStream(v);
}

void host_wait(uint64_t ns) { SDL_DelayPrecise(ns); }

uint64_t host_worked(void) { return (uint64_t)((double)clock() / CLOCKS_PER_SEC * 1e9); }

bool host_seen(void) {
#ifdef __APPLE__
    // To a Mac, a window can still be seen when the screen is off.
    if (CGDisplayIsAsleep(CGMainDisplayID())) return false;
#endif
    return host.window && !(SDL_GetWindowFlags(host.window) & (SDL_WINDOW_HIDDEN | SDL_WINDOW_MINIMIZED | SDL_WINDOW_OCCLUDED));
}

uint32_t host_mouse(float at[2]) {
    SDL_MouseButtonFlags down = SDL_GetMouseState(&at[0], &at[1]);
    return host.clicked | (down & SDL_BUTTON_LMASK ? 4 : 0);
}
