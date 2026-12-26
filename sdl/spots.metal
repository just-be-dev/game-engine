#include <metal_stdlib>
using namespace metal;

struct Spot {
    float2 at [[attribute(0)]];
    float size [[attribute(1)]];
    float angle [[attribute(2)]];
    float4 color [[attribute(3)]];
    uint cell [[attribute(4)]];
};

struct Run {
    float4 view;
    float2 shape;
    float pixels;
    int kind;
    float2 cells;
};

struct Corner {
    float4 position [[position]];
    float2 corner;
    float2 spot;
    float4 tint [[flat]];
    float radius [[flat]];
};

vertex Corner spots_vertex(Spot in [[stage_in]], uint n [[vertex_id]], constant Run &run [[buffer(0)]]) {
    const float2 corners[6] = {float2(-1, -1), float2(-1, 1), float2(1, 1), float2(-1, -1), float2(1, 1), float2(1, -1)};
    Corner out;
    out.radius = in.size * run.pixels * 0.5;
    out.corner = corners[n] * (run.kind == 0 ? (out.radius + 1.0) / max(out.radius, 0.001) : 1.0);
    float2 p = out.corner * run.shape * in.size * 0.5;
    float s = sin(in.angle), c = cos(in.angle);
    out.position = float4((in.at + float2(p.x * c - p.y * s, p.x * s + p.y * c)) * run.view.xy + run.view.zw, 0, 1);
    float across = max(run.cells.x, 1.0);
    out.spot = (float2(fmod(float(in.cell), across), floor(float(in.cell) / across)) + out.corner * 0.5 + 0.5) / max(run.cells, float2(1.0));
    out.tint = in.color;
    return out;
}

fragment float4 spots_fragment(Corner in [[stage_in]], constant int &kind [[buffer(0)]], texture2d<float> picture [[texture(0)]], sampler nearest [[sampler(0)]]) {
    if (kind == 2) return picture.sample(nearest, in.spot) * in.tint;
    if (kind == 1) return in.tint;
    return float4(in.tint.rgb, in.tint.a * clamp(in.radius - length(in.corner) * in.radius + 0.5, 0.0, 1.0));
}
