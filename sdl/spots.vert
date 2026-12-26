#version 450
// The same as in `spots.metal`. `shaders.sh` makes `spots_spirv.h` of the two.
layout(location = 0) in vec2 at;
layout(location = 1) in float size;
layout(location = 2) in float angle;
layout(location = 3) in vec4 color;
layout(location = 4) in uint cell;
layout(set = 1, binding = 0) uniform Run {
    vec4 view;    // from the run's place to the target's: times xy, plus zw
    vec2 shape;   // how wide and high one is, 1 the longer way
    float pixels; // how many pixels a step has
    int kind;     // 0 for dots, 1 for boxes, 2 for pictures
    vec2 cells;   // how many cells the picture has, across and down
} run;
layout(location = 0) out vec2 corner;
layout(location = 1) out vec2 spot;
layout(location = 2) flat out vec4 tint;
layout(location = 3) flat out float radius;
const vec2 corners[6] = vec2[6](vec2(-1, -1), vec2(-1, 1), vec2(1, 1), vec2(-1, -1), vec2(1, 1), vec2(1, -1));
void main() {
    radius = size * run.pixels * 0.5;
    // A dot has one more pixel around it, for its smooth edge.
    corner = corners[gl_VertexIndex] * (run.kind == 0 ? (radius + 1.0) / max(radius, 0.001) : 1.0);
    vec2 p = corner * run.shape * size * 0.5;
    float s = sin(angle), c = cos(angle);
    gl_Position = vec4((at + vec2(p.x * c - p.y * s, p.x * s + p.y * c)) * run.view.xy + run.view.zw, 0, 1);
    float across = max(run.cells.x, 1.0);
    spot = (vec2(mod(float(cell), across), floor(float(cell) / across)) + corner * 0.5 + 0.5) / max(run.cells, vec2(1.0));
    tint = color;
}
