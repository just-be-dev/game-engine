# raylib

The window, the keyboard, gamepads, sound and pictures come from [raylib](https://www.raylib.com) 6.2. `vendor/` has its source, so there's nothing to install. Blood compiles it with the program that uses it, and `raylib.blood` declares the parts that the engine uses.

`vendor/` is `src/` of [tag 6.2](https://github.com/raysan5/raylib/tree/6.2) (commit `02566453880e06bec97f5b8160fa6fe1e98397ca`). Nothing in it is changed. The files that this engine doesn't compile, like the ones for 3D models, are left out.

| Part                                            | License                                  |
| ----------------------------------------------- | ---------------------------------------- |
| raylib, and `rprand.h` in it                    | zlib (`vendor/LICENSE`)                  |
| GLFW, for the window and gamepads               | zlib (`vendor/external/glfw/LICENSE.md`) |
| miniaudio, `dr_wav` and `dr_mp3`, for sound     | public domain or MIT-0, in each file     |
| `stb_*`, `sinfl` and `sdefl`, for files and text | public domain or MIT, in each file       |
| glad, to find OpenGL                            | MIT, in the file                         |
