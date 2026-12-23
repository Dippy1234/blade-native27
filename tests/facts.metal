#include <metal_stdlib>
using namespace metal;
struct P { float2 one; int two; };
[[stitchable]] float4 colour(float4 s, float2 centre, float radius) { return s; }
[[stitchable]] float2 warp(float2x2 m, half3 h, uchar4 u, bool3 b) { return m[0]; }
[[stitchable]] half4 deep(P p, thread float &r, device float *q, int3 i, ulong l, float3x4 w, half4x2 z) { return 0; }
[[stitchable]] void nothing(texture2d<float> t, sampler s, array<float, 3> a, ushort2 x) {}
kernel void whole(device float *b [[buffer(0)]]) { b[0] = 1; }
