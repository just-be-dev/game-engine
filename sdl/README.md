# sdl

The part of [SDL 3](https://www.libsdl.org) that the engine uses: a window, the keyboard, gamepads, sound, and the graphics card (Metal on a Mac, Vulkan on Linux).

- `SDL/` is SDL itself, release 3.4.22, as a submodule. It's under the zlib license, which is in `SDL/LICENSE.txt`.
- `build.sh` compiles it into `lib/libSDL3.a`. That happens once, and again only if SDL or `config/` changes. It leaves out what a 2D game doesn't need, so there's no cmake and nothing to install.
- `host.c` is a small layer on top, and `host.blood` is how Blood calls it. The whole picture is a list of spots (dots, boxes, pictures and letters) that goes to the graphics card in one go.
- `spots.vert`, `spots.frag` and `spots.metal` are what the graphics card runs. After you change one, run `shaders.sh`, which needs `glslangValidator`.

The letters are the 8 by 8 ones that come with SDL. They're in the public domain.
