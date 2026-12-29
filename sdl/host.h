// What the engine asks of SDL: a window, what the player holds down, sounds, and many things to draw at once. `host.blood` has the
// same in Blood. All of it belongs on the thread that `main` runs on.
#include <stdbool.h>
#include <stdint.h>

// One thing to draw. `size` is how wide it is, or how high if it's higher, `angle` turns it to the right, and `cell` says which part of
// its picture it is.
typedef struct {
    float x, y, size, angle;
    uint8_t red, green, blue, alpha;
    uint32_t cell;
} HostSpot;

// `count` spots after each other that look alike. `picture` is one that was loaded, HOST_DOTS or HOST_BOXES. A box is `wide` by `high`,
// where the longer one is 1.
typedef struct {
    uint32_t first, count;
    int32_t picture;
    float wide, high;
    // Where they are in the window: times `scale`, plus `left` and `top`.
    float scale, left, top;
} HostRun;

enum { HOST_DOTS = -1, HOST_BOXES = -2 };

// 0, or a number for what is there now: 1 for a graphics card, 2 for a window, 4 for sound. Without `shown` there's no window, and what is
// drawn goes nowhere but `host_pixel` and `host_save`.
uint32_t host_open(uint32_t width, uint32_t height, const char *title, bool shown);
void host_close(void);
const char *host_error(void);

// The window's size, and how many pixels one step of it has.
void host_size(float size[3]);

// Look what happened. False once the window is to be closed.
bool host_look(void);
// The next key that went down since the last look but one, or 0. A key is its place on the keyboard, as in SDL_scancode.h.
uint32_t host_pressed(void);
bool host_held(uint32_t key);
// Where the mouse is in the window, and which buttons went down since the last look but one: 1 for the left one, 2 for the right. 4 if the left one is down now.
uint32_t host_mouse(float at[2]);
// The first gamepad's left stick and the buttons that are down, by SDL_GamepadButton. False if there is none.
bool host_pad(float stick[2], uint32_t *buttons);

// A PNG for `HostRun.picture`, cut into cells of `cell` by `cell` pixels, or in one piece for 0. Gives -1 if it can't be read.
int32_t host_picture(const char *path, uint32_t cell, uint32_t size[2]);
// A picture of the letters from space to '~' in cells of 8 by 8, 16 in a row.
int32_t host_letters(void);

// Draw a frame. In a window this waits until the screen can take it. With `finish`, or without a window, it's done when this returns.
bool host_draw(const HostSpot *spots, uint32_t spot_count, const HostRun *runs, uint32_t run_count, const float ground[3], bool finish);
// The last frame that was drawn with `finish`: a pixel as 0xRRGGBB, and all of it as a PNG.
uint32_t host_pixel(uint32_t x, uint32_t y);
bool host_save(const char *path);

// A WAV file to play, or -1.
int32_t host_sound(const char *path);
// `pitch` 1 is as it was recorded, 2 twice as fast.
void host_play(int32_t sound, float volume, float pitch);

// Wait for so many billionths of a second, as exactly as this computer can.
void host_wait(uint64_t ns);

// Whether any of the window can be seen. It's false when it is minimized, all of it is behind others, or a Mac's screen is off.
bool host_seen(void);
// What the cores have worked for this program since it started, in billionths of a second.
uint64_t host_worked(void);
