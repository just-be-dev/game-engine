#!/bin/sh
# Make `spots_shaders.h` of the shaders. It takes glslangValidator, and is only needed after a change of them.
set -e
cd "$(dirname "$0")"
{
    echo "// Made by shaders.sh from spots.vert, spots.frag and spots.metal."
    glslangValidator -V --quiet -g0 --vn spots_vertex_spirv -o /dev/stdout spots.vert | grep -v '^//\|#pragma'
    glslangValidator -V --quiet -g0 --vn spots_fragment_spirv -o /dev/stdout spots.frag | grep -v '^//\|#pragma'
    echo 'static const char spots_metal[] ='
    sed 's/\\/\\\\/g; s/"/\\"/g; s/^/    "/; s/$/\\n"/' spots.metal
    echo '    ;'
} > spots_shaders.h
