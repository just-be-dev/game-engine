#version 450
layout(location = 0) in vec2 corner;
layout(location = 1) in vec2 spot;
layout(location = 2) flat in vec4 tint;
layout(location = 3) flat in float radius;
layout(set = 2, binding = 0) uniform sampler2D picture;
layout(set = 3, binding = 0) uniform Kind { int kind; } run;
layout(location = 0) out vec4 color;
void main() {
    if (run.kind == 2) color = texture(picture, spot) * tint;
    else if (run.kind == 1) color = tint;
    else color = vec4(tint.rgb, tint.a * clamp(radius - length(corner) * radius + 0.5, 0.0, 1.0));
}
