#import "metal_bsp_opaque.h"
#import <Foundation/Foundation.h>
#include "../../../../games/halo/structures/native_bsp_mesh.h"

_Static_assert(sizeof(struct metal_bsp_fog) == 6 * 4 * sizeof(float), "MSL Fog layout");

_Static_assert(sizeof(struct metal_bsp_reflection) == 6 * 16, "MSL Reflection layout");

_Static_assert(sizeof(struct metal_bsp_emission) == 5 * 16, "MSL Emission layout");
_Static_assert(sizeof(struct metal_bsp_specular) == 10 * 16, "MSL Specular layout");
_Static_assert(sizeof(struct metal_bsp_shadow) == 6 * 16, "MSL Shadow layout");
_Static_assert(sizeof(struct metal_bsp_additive) == 16 * 16, "MSL Additive layout");

_Static_assert(sizeof(struct metal_bsp_water) == 6 * 16, "MSL Water layout");

_Static_assert(sizeof(struct metal_bsp_fog_screen) == 13 * 16, "MSL FogScreen layout");

@implementation HaloMetalBspOpaque
{
    id<MTLRenderPipelineState> _bakedPipeline, _albedoPipeline;
    id<MTLDepthStencilState> _depth, _albedoRejectDepth;
    id<MTLRenderPipelineState> _fogPipeline, _fogScreenMask;
    id<MTLRenderPipelineState> _fogScreenComposite[METAL_BSP_FOG_SCREEN_COMPOSITE_COUNT];
    id<MTLDepthStencilState> _fogScreenEqualWrite, _fogScreenNoDepth;
    id<MTLDepthStencilState> _equalDepth;
    id<MTLRenderPipelineState> _reflectionMaskPipeline, _reflectionPipeline, _mirrorPipeline;
    id<MTLRenderPipelineState> _specularPipeline, _pointSpecularPipeline, _spotPipeline, _diffusePipeline;
    id<MTLRenderPipelineState> _shadowPipeline, _transparentPipelines[METAL_BSP_BLEND_COUNT];
    id<MTLDepthStencilState> _shadowRejectDepth;
    id<MTLRenderPipelineState> _waterDepth, _waterOpacity, _waterBackground, _waterReflect[2];
    BOOL _reversedDepth;
    MTLWinding _winding;
}

- (instancetype)initWithDevice:(id<MTLDevice>)device
    colorFormat:(MTLPixelFormat)colorFormat depthFormat:(MTLPixelFormat)depthFormat
    sampleCount:(NSUInteger)sampleCount reversedDepth:(BOOL)reversedDepth error:(NSError **)error
{
    self = [super init];
    if (!self || !device || depthFormat == MTLPixelFormatInvalid ||
        ![device supportsTextureSampleCount:sampleCount]) return nil;

    /* Separate baked and albedo passes share one invariant vertex transform. */
    NSString *source = @"#include <metal_stdlib>\n"
        "using namespace metal;\n"
        "struct Vertex { float3 world [[attribute(0)]]; float2 uv [[attribute(1)]];\n"
        "  float2 lightUV [[attribute(2)]]; uint normal [[attribute(3)]];\n"
        "  uint binormal [[attribute(4)]]; uint tangent [[attribute(5)]]; uint incident [[attribute(6)]]; };\n"
        "struct Varying { float4 position [[position, invariant]]; float2 uv; float2 lightUV;\n"
        "  float3 incident; float incidentWeight; };\n"
        "float3 unpack_direction(uint p) {\n"
        "  return float3(int(p << 21) >> 21, int(p << 10) >> 21, int(p) >> 22) / float3(1023, 1023, 511);\n"
        "}\n"
        "float4 bsp_clip(float3 world, constant float4x4 &clip, float4 viewport) {\n"
        "  if (viewport.z <= 0) return clip * float4(world, 1);\n"
        "  float4 p;\n"
        "  for (uint i = 0; i < 4; ++i) p[i] = dot(world, clip[i].xyz) + clip[i].w;\n"
        "  return p;\n"
        "}\n"
        "float4 bsp_screen(float4 p, float4 viewport) {\n"
        "  if (viewport.z > 0) {\n"
        "    p.xyz = (p.xyz * viewport.xyz + float3(0.5, 0.5, 0) * p.w) / viewport.xyz;\n"
        "    p.z = p.w - p.z;\n"
        "  }\n"
        "  return abs(p.w) > 0 ? p : float4(0, 0, 0, -1);\n"
        "}\n"
        "float4 bsp_position(float3 world, constant float4x4 &clip, float4 viewport) {\n"
        "  return bsp_screen(bsp_clip(world, clip, viewport), viewport);\n"
        "}\n"
        "vertex Varying bsp_vertex(Vertex in [[stage_in]], constant float4x4 &clip [[buffer(1)]],\n"
        "                          constant float4 &viewport [[buffer(2)]]) {\n"
        "  float4 p = bsp_position(in.world, clip, viewport);\n"
        "  float3 v = unpack_direction(in.incident);\n"
        "  float l2 = dot(v, v);\n"
        "  float3 d = float3(dot(v, unpack_direction(in.tangent)), dot(v, unpack_direction(in.binormal)),\n"
        "                    dot(v, unpack_direction(in.normal)));\n"
        "  return { p, in.uv, in.lightUV, d * rsqrt(max(l2, 1e-12f)), saturate(l2) };\n"
        "}\n"
        "float3 bsp_detail(float3 base, float3 detail, uint operation) {\n"
        "  if (operation == 1) return base * detail;\n"
        "  if (operation == 2) return saturate(base + 2 * detail - 1);\n"
        "  return saturate(2 * base * detail);\n"
        "}\n"
        "struct Emission { float4 primary, secondary, on, off, controls; };\n"
        "float3 bsp_emission(float4 mask, constant Emission &p) {\n"
        "  float a = clamp(p.controls.z + 0.5f - mask.b, -1.0f, 1.0f);\n"
        "  float b = clamp(mask.a + 0.5f - p.controls.z, -1.0f, 1.0f);\n"
        "  float phase = a >= 0.5f ? b : a;\n"
        "  float ramp = saturate(8 * phase * phase - 1);\n"
        "  float3 plasma = saturate(p.on.rgb * (ramp * ramp) + p.off.rgb);\n"
        "  return saturate(p.primary.rgb * mask.r + p.secondary.rgb * mask.g + plasma * mask.b);\n"
        "}\n"
        "fragment float4 bsp_baked(Varying in [[stage_in]],\n"
        "  texture2d<float> light [[texture(1)]], texture2d<float> bump [[texture(4)]],\n"
        "  texture2d<float> emission [[texture(6)]], constant float4 *params [[buffer(0)]],\n"
        "  constant Emission &emit [[buffer(1)]]) {\n"
        "  constexpr sampler baseSampler(address::repeat, filter::linear, mip_filter::linear);\n"
        "  constexpr sampler lightSampler(address::clamp_to_edge, filter::linear, mip_filter::linear);\n"
        "  float2 uv = in.uv + params[1].zw;\n"
        "  float3 baked = light.sample(lightSampler, in.lightUV).rgb;\n"
        "  if (params[3].w == 0) return float4(baked, 1);\n"
        "  float4 surface = bump.sample(baseSampler, uv * params[1].xy);\n"
        "  if (params[3].w > 1 && surface.a < 0.5f) discard_fragment();\n"
        /* Replace the legacy normalization cube with an analytic direction. */
        "  float3 direction = in.incident * rsqrt(max(dot(in.incident, in.incident), 1e-12f));\n"
        "  float incident = saturate(dot(2 * surface.rgb - 1, direction));\n"
        "  float transfer = mix(1.0f, incident, in.incidentWeight);\n"
        "  baked *= params[2].rgb * transfer;\n"
        "  if (emit.controls.x > 0) {\n"
        "    constexpr sampler nearestSampler(address::repeat, filter::nearest, mip_filter::nearest);\n"
        "    float2 emitUV = uv * emit.controls.y;\n"
        "    float4 mask = emit.controls.w > 0 ? emission.sample(nearestSampler, emitUV) : emission.sample(baseSampler, emitUV);\n"
        "    baked += bsp_emission(mask, emit);\n"
        "  }\n"
        /* Bump alpha is written here, before shadows and albedo multiply it. */
        "  return float4(saturate(baked), surface.a);\n"
        "}\n"
        "fragment float4 bsp_albedo(Varying in [[stage_in]],\n"
        "  texture2d<float> base [[texture(0)]], texture2d<float> detail [[texture(2)]],\n"
        "  texture2d<float> micro [[texture(3)]], texture2d<float> secondary [[texture(5)]],\n"
        "  constant float4 *params [[buffer(0)]]) {\n"
        "  constexpr sampler s(address::repeat, filter::linear, mip_filter::linear);\n"
        "  float2 uv = in.uv + params[1].zw;\n"
        "  float4 color = base.sample(s, uv);\n"
        "  if (params[3].w == 0) return float4(color.rgb, 1);\n"
        "  float4 primary = detail.sample(s, uv * params[0].xy);\n"
        "  float4 alternate = secondary.sample(s, uv * params[3].xy);\n"
        "  uint mode = uint(params[3].z);\n"
        "  float4 detailBlend = mix(alternate, primary, mode != 0 ? color.a : alternate.a);\n"
        "  float4 fine = micro.sample(s, uv * params[0].zw);\n"
        "  uint operation = uint(params[2].w);\n"
        "  color.rgb = bsp_detail(color.rgb, detailBlend.rgb, operation & 3);\n"
        "  color.rgb = bsp_detail(color.rgb, fine.rgb, operation >> 2);\n"
        "  float mask = mode == 2 ? color.a : detailBlend.a * (mode == 0 ? color.a : 1);\n"
        "  return float4(color.rgb, mask * fine.a);\n"
        "}\n"
        "struct FogVarying { float4 position [[position, invariant]]; float atmospheric; float2 planar; };\n"
        "struct Fog { float4 coordinates[3]; float4 atmosphere; float4 planar; float4 density; };\n"
        "vertex FogVarying bsp_fog_vertex(Vertex in [[stage_in]], constant float4x4 &clip [[buffer(1)]],\n"
        "    constant float4 &viewport [[buffer(2)]], constant Fog &fog [[buffer(3)]]) {\n"
        "  float3 uv;\n"
        "  for (uint i = 0; i < 3; ++i) uv[i] = dot(in.world, fog.coordinates[i].xyz) + fog.coordinates[i].w;\n"
        "  return {bsp_position(in.world, clip, viewport), uv.x, uv.zy};\n"
        "}\n"
        "fragment float4 bsp_fog(FogVarying in [[stage_in]], constant Fog &fog [[buffer(0)]],\n"
        "    texture2d<float> atmospheric [[texture(0)]], texture2d<float> planar [[texture(1)]]) {\n"
        "  constexpr sampler densitySampler(address::clamp_to_edge, filter::linear, mip_filter::linear);\n"
        "  float a = atmospheric.sample(densitySampler, float2(in.atmospheric, 0)).a;\n"
        "  float4 p = planar.sample(densitySampler, in.planar);\n"
        /* Keep the legacy density channels and premultiplied color mix. */
        "  float atmosphereWeight = a * fog.density.x;\n"
        "  float planarWeight = saturate(dot(p.ab, fog.density.zw));\n"
        "  float alpha = 1 - (1 - atmosphereWeight) * (1 - planarWeight);\n"
        "  if (alpha < 0.5f / 255.0f) discard_fragment();\n"
        "  float3 rgb = fog.atmosphere.rgb * atmosphereWeight * (1 - (1 - fog.atmosphere.a) * planarWeight)\n"
        "             + fog.planar.rgb * planarWeight * (1 - a * fog.density.y);\n"
        "  return saturate(float4(rgb, alpha));\n"
        "}\n"
        "struct FogScreenMask { float4 plane; float nearRatio; };\n"
        "struct FogScreenVarying { float4 position [[position, invariant]]; float2 uv; };\n"
        "vertex FogScreenVarying fog_screen_mask_vertex(Vertex in [[stage_in]],\n"
        "    constant float4x4 &clip [[buffer(1)]], constant float4 &viewport [[buffer(2)]],\n"
        "    constant FogScreenMask &p [[buffer(3)]]) {\n"
        "  return {bsp_position(in.world, clip, viewport), float2(dot(in.world, p.plane.xyz) + p.plane.w, 0)};\n"
        "}\n"
        "fragment float4 fog_screen_mask(FogScreenVarying in [[stage_in]],\n"
        "    constant FogScreenMask &p [[buffer(0)]], texture2d<float> density [[texture(0)]]) {\n"
        "  constexpr sampler s(address::clamp_to_edge, filter::linear, mip_filter::linear);\n"
        /* The legacy final combiner inverts R0.a: destination alpha holds visibility. */
        "  return float4(0, 0, 0, 1 - mix(p.nearRatio, 1.0f, density.sample(s, in.uv).b));\n"
        "}\n"
        "struct FogScreen { float4 uv[4][2]; float4 weights[4]; float4 tint; };\n"
        "vertex FogScreenVarying fog_screen_quad(uint id [[vertex_id]], constant float4 &viewport [[buffer(2)]]) {\n"
        "  float2 xy = float2((id & 1) ? 1 : -1, (id & 2) ? -1 : 1);\n"
        "  return {bsp_screen(float4(xy, 0.5f, 1), viewport), xy};\n"
        "}\n"
        "float fog_screen_layer(texture2d<float> map, float2 xy, constant float4 *uv, float3 weight) {\n"
        "  constexpr sampler s(address::repeat, filter::linear, mip_filter::linear);\n"
        "  float2 st = float2(dot(xy, uv[0].xy) + uv[0].w, dot(xy, uv[1].xy) + uv[1].w);\n"
        "  return saturate(dot(map.sample(s, st).rgb, weight));\n"
        "}\n"
        "fragment float4 fog_screen_composite(FogScreenVarying in [[stage_in]],\n"
        "    constant FogScreen &p [[buffer(0)]], constant uint &layers [[buffer(1)]],\n"
        "    texture2d<float> t0 [[texture(0)]], texture2d<float> t1 [[texture(1)]],\n"
        "    texture2d<float> t2 [[texture(2)]], texture2d<float> t3 [[texture(3)]]) {\n"
        "  float a = fog_screen_layer(t0,in.uv,p.uv[0],p.weights[0].rgb);\n"
        "  float b = layers > 1 ? fog_screen_layer(t1,in.uv,p.uv[1],p.weights[1].rgb) : 0;\n"
        "  float c = layers > 2 ? fog_screen_layer(t2,in.uv,p.uv[2],p.weights[2].rgb) : 0;\n"
        "  float d = layers > 3 ? fog_screen_layer(t3,in.uv,p.uv[3],p.weights[3].rgb) : 0;\n"
        "  float transmittance = ((1-a)*(1-b))*((1-c)*(1-d));\n"
        "  return float4((a + (1-a)*(b + (1-b)*(c + (1-c)*d))) * p.tint.rgb, transmittance);\n"
        "}\n"
        "struct Reflection { float4 eye, facing, perpendicular, parallel, uv; uint4 flags; };\n"
        "struct ReflectionVarying { float4 position [[position, invariant]]; float2 uv;\n"
        "    float3 normal, binormal, tangent, eye, flatDirection, tangentFacing, projected; };\n"
        "vertex ReflectionVarying bsp_reflection_vertex(Vertex in [[stage_in]],\n"
        "    constant float4x4 &clip [[buffer(1)]], constant float4 &viewport [[buffer(2)]],\n"
        "    constant Reflection &p [[buffer(3)]]) {\n"
        "  float3 n = unpack_direction(in.normal), b = unpack_direction(in.binormal), t = unpack_direction(in.tangent);\n"
        "  float3 eye = p.eye.xyz - in.world;\n"
        "  float3 flatDirection = 2 * n * dot(n, eye) - eye;\n"
        "  float3 facing = p.flags.x == 3 ? p.eye.xyz : p.facing.xyz;\n"
        "  float3 tFacing = float3(dot(facing,t), dot(facing,b), dot(facing,n));\n"
        "  if (p.flags.x == 2) eye = float3(dot(eye,t), dot(eye,b), dot(eye,unpack_direction(in.incident)));\n"
        /* Project from the unadjusted primary clip coordinates, before the raster half-pixel offset. */
        "  float4 projected = bsp_clip(in.world, clip, viewport);\n"
        "  return { bsp_screen(projected, viewport), (in.uv + p.uv.zw) * p.uv.xy,\n"
        "    n, b, t, eye, flatDirection, tFacing, float3(projected.xy + projected.w, 2 * projected.w) };\n"
        "}\n"
        "fragment float4 bsp_reflection_mask(Varying in [[stage_in]], constant Reflection &p [[buffer(0)]],\n"
        "    texture2d<float> light [[texture(0)]]) {\n"
        "  constexpr sampler lightSampler(address::clamp_to_edge, filter::linear, mip_filter::linear);\n"
        "  float luminance = saturate(dot(light.sample(lightSampler, in.lightUV).rgb, float3(128,176,80) / 255));\n"
        "  return float4(0, 0, 0, mix(p.parallel.a, 1.0f, luminance));\n"
        "}\n"
        "float4 bsp_reflection_color(float3 reflected, float incidence, float3 bumpRGB, constant Reflection &p) {\n"
        "  float4 tint = mix(p.parallel, p.perpendicular, incidence * incidence);\n"
        "  float3 color = mix(reflected * reflected * reflected * reflected, reflected, tint.rgb) * tint.a;\n"
        "  if (p.flags.z) color *= bumpRGB;\n"
        "  return float4(color, 0);\n"
        "}\n"
        "fragment float4 bsp_reflection(ReflectionVarying in [[stage_in]], constant Reflection &p [[buffer(0)]],\n"
        "    texture2d<float> bump [[texture(0)]], texturecube<float> normalization [[texture(1)]],\n"
        "    texturecube<float> environment [[texture(2)]]) {\n"
        "  constexpr sampler surfaceSampler(address::repeat, filter::linear, mip_filter::linear);\n"
        "  constexpr sampler cubeSampler(address::clamp_to_edge, filter::linear, mip_filter::linear);\n"
        "  constexpr sampler normalSampler(address::clamp_to_edge, mag_filter::linear, min_filter::nearest, mip_filter::nearest);\n"
        "  float3 direction = in.flatDirection;\n"
        "  float3 facing = p.facing.xyz;\n"
        "  float3 n = in.normal;\n"
        "  float3 bumpRGB = (p.flags.y || p.flags.z) ? bump.sample(surfaceSampler, in.uv).rgb : float3(0.5,0.5,1);\n"
        "  if (p.flags.x != 1) {\n"
        "    float3 surface = (bumpRGB * 255 - 128) / 127;\n"
        "    n = surface.x * in.tangent + surface.y * in.binormal + surface.z * in.normal;\n"
        "    direction = 2 * n * dot(n, in.eye) / max(dot(n,n), 1.0e-20f) - in.eye;\n"
        "  } else if (p.flags.y) {\n"
        "    n = in.tangentFacing;\n"
        "    facing = 2 * bumpRGB - 1;\n"
        "  }\n"
        "  float incidence = saturate(dot(2 * normalization.sample(normalSampler, n).rgb - 1, facing));\n"
        "  return bsp_reflection_color(environment.sample(cubeSampler, direction).rgb, incidence, bumpRGB, p);\n"
        "}\n"
        "fragment float4 bsp_mirror(ReflectionVarying in [[stage_in]], constant Reflection &p [[buffer(0)]],\n"
        "    texture2d<float> bump [[texture(0)]], texturecube<float> normalization [[texture(1)]],\n"
        "    texture2d<float> secondary [[texture(2)]]) {\n"
        "  constexpr sampler surfaceSampler(address::repeat, filter::linear, mip_filter::linear);\n"
        "  constexpr sampler mirrorSampler(address::clamp_to_edge, filter::linear);\n"
        "  constexpr sampler normalSampler(address::clamp_to_edge, mag_filter::linear, min_filter::nearest, mip_filter::nearest);\n"
        "  float3 bumpRGB = (p.flags.y || p.flags.z) ? bump.sample(surfaceSampler, in.uv).rgb : float3(0.5,0.5,1);\n"
        "  float3 n = p.flags.y ? in.tangentFacing : in.normal;\n"
        "  float3 facing = p.flags.y ? 2 * bumpRGB - 1 : p.facing.xyz;\n"
        "  float incidence = saturate(dot(2 * normalization.sample(normalSampler, n).rgb - 1, facing));\n"
        "  float2 uv = in.projected.xy / (in.projected.z != 0 ? in.projected.z : 1);\n"
        "  return bsp_reflection_color(secondary.sample(mirrorSampler, uv).rgb, incidence, bumpRGB, p);\n"
        "}\n"
        "struct Specular { float4 eye, uv, perpendicular, parallel; uint4 flags; float4 light; float4 gel[4]; };\n"
        "struct SpecularVarying { float4 position [[position, invariant]];\n"
        "  float2 uv; float3 lightUV, eye, incident, gel; float fade; };\n"
        "float3 bsp_tangent_direction(Vertex in, float3 direction) {\n"
        "  return float3(dot(direction, unpack_direction(in.tangent)),\n"
        "                dot(direction, unpack_direction(in.binormal)),\n"
        "                dot(direction, unpack_direction(in.normal)));\n"
        "}\n"
        "vertex SpecularVarying bsp_specular_vertex(Vertex in [[stage_in]],\n"
        "    constant float4x4 &clip [[buffer(1)]], constant float4 &viewport [[buffer(2)]],\n"
        "    constant Specular &p [[buffer(3)]]) {\n"
        "  float3 incident = unpack_direction(in.incident);\n"
        "  incident *= rsqrt(max(dot(incident, incident), 1e-20f));\n"
        "  float3 lightUV = float3(in.lightUV, 0);\n"
        "  if (p.flags.w) {\n"
        "    incident = p.light.xyz - in.world;\n"
        "    lightUV = 0.5f - incident * p.light.w;\n"
        "  }\n"
        "  float3 gel = float3(dot(incident,p.gel[0].xyz), dot(incident,p.gel[1].xyz),\n"
        "                      dot(incident,p.gel[2].xyz));\n"
        "  float fade = dot(-incident, p.gel[3].xyz) + p.gel[3].w;\n"
        "  return {bsp_position(in.world, clip, viewport), (in.uv + p.uv.zw) * p.uv.xy,\n"
        "    lightUV, bsp_tangent_direction(in, p.eye.xyz - in.world),\n"
        "    bsp_tangent_direction(in, incident), gel, fade};\n"
        "}\n"
        "float bsp_square(float x) { return x * x; }\n"
        "float4 bsp_specular_lobe(SpecularVarying in, texture2d<float> bump,\n"
        "    texturecube<float> normalization, constant Specular &p, float3 light) {\n"
        "  constexpr sampler surfaceSampler(address::repeat, filter::linear, mip_filter::linear);\n"
        "  constexpr sampler normalSampler(address::clamp_to_edge, filter::linear, mip_filter::linear);\n"
        "  float3 surface = bump.sample(surfaceSampler, in.uv).rgb;\n"
        "  float3 eye = 2 * normalization.sample(normalSampler, in.eye).rgb - 1;\n"
        "  float3 incident = 2 * normalization.sample(normalSampler, in.incident).rgb - 1;\n"
        "  float3 n = p.flags.x ? float3(0,0,1) : 2 * surface - 1;\n"
        "  float incidence = clamp(dot(n, eye), -1.0f, 1.0f);\n"
        /* The reflection enters the next dot product as a signed combiner result. */
        "  float3 reflected = clamp(2 * n * incidence - eye, -1.0f, 1.0f);\n"
        "  float highlight = saturate(dot(reflected, incident));\n"
        "  float fourth = bsp_square(bsp_square(highlight));\n"
        "  float lobe = bsp_square(fourth);\n"
        "  if (p.flags.y) lobe = bsp_square(bsp_square(lobe));\n"
        "  float3 tint = mix(p.parallel.rgb, p.perpendicular.rgb, saturate(incidence));\n"
        "  if (p.flags.x) light *= surface;\n"
        "  float scale = p.flags.z ? 4.0f : 2.0f;\n"
        "  float3 color = saturate(tint * light * scale);\n"
        "  if (3 * saturate(dot(tint, light) * scale) * fourth < 0.5f / 255) discard_fragment();\n"
        "  float weight = saturate(8 * bsp_square(eye.z)) * saturate(8 * bsp_square(incident.z));\n"
        "  return float4(color * (weight * p.eye.w * lobe), 0);\n"
        "}\n"
        "fragment float4 bsp_specular(SpecularVarying in [[stage_in]],\n"
        "    texture2d<float> bump [[texture(0)]], texture2d<float> lightmap [[texture(1)]],\n"
        "    texturecube<float> normalization [[texture(2)]], constant Specular &p [[buffer(0)]]) {\n"
        "  constexpr sampler lightSampler(address::clamp_to_edge, filter::linear, mip_filter::linear);\n"
        "  float3 rgb = lightmap.sample(lightSampler, in.lightUV.xy).rgb;\n"
        "  float baked = saturate(dot(rgb, float3(128.0f / 255)));\n"
        "  return bsp_specular_lobe(in, bump, normalization, p, float3(baked)) * (128.0f / 255);\n"
        "}\n"
        "fragment float4 bsp_point_specular(SpecularVarying in [[stage_in]],\n"
        "    texture2d<float> bump [[texture(0)]], texture3d<float> volume [[texture(1)]],\n"
        "    texturecube<float> normalization [[texture(2)]], constant Specular &p [[buffer(0)]]) {\n"
        "  constexpr sampler lightSampler(address::clamp_to_zero, filter::linear, mip_filter::linear);\n"
        "  float3 falloff = volume.sample(lightSampler, in.lightUV).rgb;\n"
        "  return bsp_specular_lobe(in, bump, normalization, p, falloff);\n"
        "}\n"
        "fragment float4 bsp_spot_specular(SpecularVarying in [[stage_in]],\n"
        "    texture2d<float> bump [[texture(0)]], texturecube<float> gel [[texture(1)]],\n"
        "    texturecube<float> normalization [[texture(2)]], constant Specular &p [[buffer(0)]]) {\n"
        "  constexpr sampler gelSampler(address::clamp_to_edge, filter::linear, mip_filter::linear);\n"
        "  float3 projected = gel.sample(gelSampler, in.gel).rgb;\n"
        "  return bsp_specular_lobe(in, bump, normalization, p, projected) * (1 - saturate(in.fade));\n"
        "}\n"
        "fragment float4 bsp_dynamic_diffuse(SpecularVarying in [[stage_in]],\n"
        "    texture2d<float> bump [[texture(0)]], texturecube<float> gel [[texture(1)]],\n"
        "    texturecube<float> normalization [[texture(2)]], texture3d<float> volume [[texture(3)]],\n"
        "    sampler volumeSampler [[sampler(0)]], constant Specular &p [[buffer(0)]]) {\n"
        "  constexpr sampler surfaceSampler(address::repeat, filter::linear, mip_filter::linear);\n"
        "  constexpr sampler gelSampler(address::clamp_to_edge, filter::linear, mip_filter::linear);\n"
        "  constexpr sampler normalSampler(address::clamp_to_edge, mag_filter::linear, min_filter::nearest, mip_filter::nearest);\n"
        "  float3 incident = 2 * normalization.sample(normalSampler, in.incident).rgb - 1;\n"
        "  float3 n = 2 * bump.sample(surfaceSampler, in.uv).rgb - 1;\n"
        "  float3 projected = gel.sample(gelSampler, in.gel).rgb;\n"
        "  float3 lit = projected * volume.sample(volumeSampler, in.lightUV).rgb;\n"
        "  lit *= saturate(dot(n, incident)) * saturate(8 * bsp_square(incident.z));\n"
        "  if (dot(lit, p.perpendicular.rgb) < 0.5f / 255) discard_fragment();\n"
        "  return float4(lit * p.perpendicular.rgb * p.parallel.rgb, 0);\n"
        "}\n"
        "struct Shadow { float4 projection[5]; float4 color; };\n"
        "struct ShadowVarying { float4 position [[position, invariant]]; float2 uv, fadeUV; float facing; };\n"
        "vertex ShadowVarying bsp_shadow_vertex(Vertex in [[stage_in]],\n"
        "    constant float4x4 &clip [[buffer(1)]], constant float4 &viewport [[buffer(2)]],\n"
        "    constant Shadow &p [[buffer(3)]]) {\n"
        "  float4 uv;\n"
        "  for (uint i = 0; i < 4; ++i) uv[i] = dot(in.world, p.projection[i].xyz) + p.projection[i].w;\n"
        "  float facing = saturate(dot(-p.projection[4].xyz, unpack_direction(in.normal)));\n"
        "  return {bsp_position(in.world, clip, viewport), uv.xy, uv.zw, facing};\n"
        "}\n"
        "fragment float4 bsp_shadow(ShadowVarying in [[stage_in]], constant Shadow &p [[buffer(0)]],\n"
        "    texture2d<float> shadowMap [[texture(0)]], texture2d<float> fadeMap [[texture(1)]]) {\n"
        "  constexpr sampler maskSampler(address::clamp_to_zero, filter::linear);\n"
        "  constexpr sampler fadeSampler(address::clamp_to_edge, filter::linear, mip_filter::linear);\n"
        "  float3 fade = 1 - fadeMap.sample(fadeSampler, in.fadeUV).rgb;\n"
        "  float3 shadow = shadowMap.sample(maskSampler, in.uv).rgb * (1 - p.color.rgb) * fade * in.facing;\n"
        "  float alpha = saturate(shadow.r + shadow.g + shadow.b);\n"
        "  if (alpha < 0.5f / 255.0f) discard_fragment();\n"
        "  return float4(shadow, alpha);\n"
        "}\n"
        "struct Additive { float4 uv[8], fog[3], weight, facing, shield, tint; uint4 flags; };\n"
        "struct AdditiveVarying { float4 position [[position, invariant]]; float4 uv01, uv23; float visibility; };\n"
        "vertex AdditiveVarying bsp_additive_vertex(Vertex in [[stage_in]], constant float4x4 &clip [[buffer(1)]],\n"
        "    constant float4 &viewport [[buffer(2)]], constant Additive &p [[buffer(3)]]) {\n"
        "  float4 uv01, uv23;\n"
        "  for (uint i = 0; i < 4; ++i) {\n"
        "    uv01[i] = dot(in.uv, p.uv[i].xy) + p.uv[i].w;\n"
        "    uv23[i] = dot(in.uv, p.uv[i+4].xy) + p.uv[i+4].w;\n"
        "  }\n"
        "  float3 d;\n"
        "  for (uint i = 0; i < 3; ++i) d[i] = saturate(dot(in.world, p.fog[i].xyz) + p.fog[i].w);\n"
        "  float planar = min(dot(d.yz,d.yz), 1.0f);\n"
        "  planar = mix(planar * planar, 1.0f, p.weight.y) * p.weight.z;\n"
        "  float visibility = saturate((1 - d.x * p.weight.x) * (1 - planar) * p.weight.w);\n"
        "  if (p.shield.x && p.facing.w) {\n"
        "    visibility = saturate(abs(dot(p.facing.xyz, unpack_direction(in.normal))) * visibility);\n"
        "  }\n"
        "  return { bsp_position(in.world, clip, viewport), uv01, uv23, visibility };\n"
        "}\n"
        "fragment float4 bsp_additive(AdditiveVarying in [[stage_in]], constant Additive &p [[buffer(0)]],\n"
        "    array<texture2d<float>, 4> maps [[texture(0)]], array<sampler, 4> samplers [[sampler(0)]]) {\n"
        "  float4 a = maps[0].sample(samplers[0], in.uv01.xy);\n"
        "  if (!p.shield.x) {\n"
        "    uint blend = p.flags.x;\n"
        "    float alpha = a.a;\n"
        "    if (blend == 1 || blend == 7) alpha *= in.visibility;\n"
        "    if (p.flags.z && alpha < 0.5f) discard_fragment();\n"
        "    if (blend == 1) return float4(a.rgb, alpha);\n"
        "    float neutral = blend == 3 ? 0.5f : (blend == 2 || blend == 5 ? 1.0f : 0.0f);\n"
        "    return float4(mix(float3(neutral), a.rgb, in.visibility), alpha);\n"
        "  }\n"
        "  float b = maps[1].sample(samplers[1], in.uv01.zw).a;\n"
        "  float c = maps[2].sample(samplers[2], in.uv23.xy).a;\n"
        "  float4 d = maps[3].sample(samplers[3], in.uv23.zw);\n"
        "  float intensity = mix(mix(c, a.a, p.shield.z), 0.5f, d.a);\n"
        "  float edge = mix(mix(0.5f, b, p.shield.y), 0.5f, d.a);\n"
        /* The two mux stages choose their right operand at alpha >= 0.5. */
        "  float alpha = edge + (0.5f - intensity);\n"
        "  float ramp = max(alpha >= 0.5f ? intensity + (0.5f - edge) : alpha, 0.0f);\n"
        "  alpha = saturate(4 * ramp * ramp);\n"
        "  ramp = alpha >= 0.5f ? 2 * alpha - 1 : 0;\n"
        "  alpha = ramp * ramp;\n"
        "  alpha = alpha * (2 - alpha);\n"
        "  float3 rgb = saturate((alpha + p.tint.rgb) * d.rgb);\n"
        "  return float4(rgb * in.visibility, 0);\n"
        "}\n"
        "struct Water { float4 eye, ripple, fog, tint, opacity; uint4 flags; };\n"
        "struct WaterVarying { float4 position [[position, invariant]]; float2 uv, waveUV;\n"
        "    float3 normal, binormal, tangent, eye, tangentEye; float fog; };\n"
        "vertex WaterVarying bsp_water_vertex(Vertex in [[stage_in]], constant float4x4 &clip [[buffer(1)]],\n"
        "    constant float4 &viewport [[buffer(2)]], constant Water &p [[buffer(3)]]) {\n"
        "  float3 n = unpack_direction(in.normal), b = unpack_direction(in.binormal), t = unpack_direction(in.tangent);\n"
        "  float3 eye = p.eye.xyz - in.world;\n"
        "  return { bsp_position(in.world, clip, viewport), in.uv, in.uv * p.ripple.xy + p.ripple.zw,\n"
        "    n, b, t, eye, float3(dot(eye,t), dot(eye,b), dot(eye,n)), dot(in.world, p.fog.xyz) + p.fog.w };\n"
        "}\n"
        "fragment float4 bsp_water_opacity(WaterVarying in [[stage_in]], constant Water &p [[buffer(0)]],\n"
        "    texture2d<float> base [[texture(0)]], texturecube<float> normal [[texture(2)]]) {\n"
        "  constexpr sampler smooth(address::clamp_to_edge, filter::linear, mip_filter::linear);\n"
        "  float4 n = normal.sample(smooth, in.tangentEye);\n"
        "  float opacity = (1 - n.b) * p.opacity.x + n.b * p.opacity.y;\n"
        "  return float4(0, 0, 0, opacity * base.sample(smooth, in.uv).a);\n"
        "}\n"
        "fragment float4 bsp_water_background(WaterVarying in [[stage_in]], constant Water &p [[buffer(0)]],\n"
        "    texture2d<float> base [[texture(0)]]) {\n"
        "  constexpr sampler smooth(address::clamp_to_edge, filter::linear, mip_filter::linear);\n"
        "  float fog = p.opacity.w ? saturate(in.fog) : 0;\n"
        "  return float4(mix(base.sample(smooth, in.uv).rgb, float3(1), fog), 0);\n"
        "}\n"
        "fragment float4 bsp_water_reflect(WaterVarying in [[stage_in]], constant Water &p [[buffer(0)]],\n"
        "    texture2d<float> ripple [[texture(1)]], texturecube<float> reflection [[texture(3)]]) {\n"
        "  constexpr sampler wave(address::repeat, filter::linear, mip_filter::linear);\n"
        "  constexpr sampler smooth(address::clamp_to_edge, filter::linear, mip_filter::linear);\n"
        "  float3 bump = (ripple.sample(wave, in.waveUV, bias(p.opacity.z)).rgb * 255 - 128) / 127;\n"
        "  float3 n = in.tangent * bump.x + in.binormal * bump.y + in.normal * bump.z;\n"
        "  float3 direction = 2 * n * dot(n, in.eye) / max(dot(n,n), 1.0e-20f) - in.eye;\n"
        "  float3 color = reflection.sample(smooth, direction).rgb;\n"
        "  float3 soft = color * color; soft *= soft; soft *= soft;\n"
        "  float fog = p.opacity.w ? saturate(in.fog) : 1;\n"
        "  return float4(mix(soft, color, p.tint.rgb) * fog, 0);\n"
        "}\n";
    MTLCompileOptions *options = [MTLCompileOptions new];
    if (@available(macOS 15.0, iOS 18.0, tvOS 18.0, visionOS 2.0, *))
        options.mathMode = MTLMathModeSafe;
    else
        options.fastMathEnabled = NO;
    options.preserveInvariance = YES;
    id<MTLLibrary> library = [device newLibraryWithSource:source options:options error:error];
    if (!library) return nil;

    MTLVertexDescriptor *layout = [MTLVertexDescriptor vertexDescriptor];
    layout.attributes[0].format = MTLVertexFormatFloat3;
    layout.attributes[0].offset = offsetof(struct halo_bsp_mesh_vertex, position);
    layout.attributes[1].format = MTLVertexFormatFloat2;
    layout.attributes[1].offset = offsetof(struct halo_bsp_mesh_vertex, uv);
    layout.attributes[2].format = MTLVertexFormatFloat2;
    layout.attributes[2].offset = offsetof(struct halo_bsp_mesh_vertex, lightmap_uv);
    const NSUInteger offsets[] = {offsetof(struct halo_bsp_mesh_vertex, normal),
        offsetof(struct halo_bsp_mesh_vertex, binormal), offsetof(struct halo_bsp_mesh_vertex, tangent),
        offsetof(struct halo_bsp_mesh_vertex, incident_radiosity)};
    for (NSUInteger i = 0; i < 4; ++i) {
        layout.attributes[3 + i].format = MTLVertexFormatUInt;
        layout.attributes[3 + i].offset = offsets[i];
    }
    layout.layouts[0].stride = sizeof(struct halo_bsp_mesh_vertex);

    MTLRenderPipelineDescriptor *description = [MTLRenderPipelineDescriptor new];
    description.label = @"Native BSP baked illumination";
    description.vertexFunction = [library newFunctionWithName:@"bsp_vertex"];
    description.fragmentFunction = [library newFunctionWithName:@"bsp_baked"];
    description.vertexDescriptor = layout;
    description.colorAttachments[0].pixelFormat = colorFormat;
    description.depthAttachmentPixelFormat = depthFormat;
    if (depthFormat == MTLPixelFormatDepth32Float_Stencil8)
        description.stencilAttachmentPixelFormat = depthFormat;
    description.rasterSampleCount = sampleCount;
    _bakedPipeline = [device newRenderPipelineStateWithDescriptor:description error:error];
    if (!_bakedPipeline) return nil;
    MTLDepthStencilDescriptor *depth = [MTLDepthStencilDescriptor new];
    depth.depthCompareFunction = reversedDepth ? MTLCompareFunctionGreaterEqual : MTLCompareFunctionLessEqual;
    depth.depthWriteEnabled = YES;
    _depth = [device newDepthStencilStateWithDescriptor:depth];
    if (sampleCount == 1) {
        MTLRenderPipelineColorAttachmentDescriptor *attachment = description.colorAttachments[0];
        description.label = @"Native BSP albedo and specular mask";
        description.fragmentFunction = [library newFunctionWithName:@"bsp_albedo"];
        attachment.blendingEnabled = YES;
        attachment.sourceRGBBlendFactor = MTLBlendFactorDestinationColor;
        attachment.sourceAlphaBlendFactor = MTLBlendFactorDestinationAlpha;
        attachment.destinationRGBBlendFactor = MTLBlendFactorZero;
        attachment.destinationAlphaBlendFactor = MTLBlendFactorZero;
        _albedoPipeline = [device newRenderPipelineStateWithDescriptor:description error:error];
        if (!_albedoPipeline) return nil;

        description.label = @"Native BSP atmospheric and planar fog";
        description.vertexFunction = [library newFunctionWithName:@"bsp_fog_vertex"];
        description.fragmentFunction = [library newFunctionWithName:@"bsp_fog"];
        attachment.writeMask = MTLColorWriteMaskRed | MTLColorWriteMaskGreen | MTLColorWriteMaskBlue;
        attachment.blendingEnabled = YES;
        attachment.sourceRGBBlendFactor = MTLBlendFactorOne;
        attachment.destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
        _fogPipeline = [device newRenderPipelineStateWithDescriptor:description error:error];
        if (!_fogPipeline) return nil;
        depth.depthCompareFunction = MTLCompareFunctionEqual;
        depth.depthWriteEnabled = NO;
        _equalDepth = [device newDepthStencilStateWithDescriptor:depth];
        if (!_equalDepth) return nil;

        description.label = @"Native BSP reflection mask";
        description.vertexFunction = [library newFunctionWithName:@"bsp_vertex"];
        description.fragmentFunction = [library newFunctionWithName:@"bsp_reflection_mask"];
        attachment.writeMask = MTLColorWriteMaskAlpha;
        attachment.sourceAlphaBlendFactor = MTLBlendFactorDestinationAlpha;
        attachment.destinationAlphaBlendFactor = MTLBlendFactorZero;
        _reflectionMaskPipeline = [device newRenderPipelineStateWithDescriptor:description error:error];
        if (!_reflectionMaskPipeline) return nil;

        description.label = @"Native BSP cubemap reflection";
        description.vertexFunction = [library newFunctionWithName:@"bsp_reflection_vertex"];
        description.fragmentFunction = [library newFunctionWithName:@"bsp_reflection"];
        attachment.writeMask = MTLColorWriteMaskRed | MTLColorWriteMaskGreen | MTLColorWriteMaskBlue;
        attachment.sourceRGBBlendFactor = MTLBlendFactorDestinationAlpha;
        attachment.destinationRGBBlendFactor = MTLBlendFactorOne;
        _reflectionPipeline = [device newRenderPipelineStateWithDescriptor:description error:error];
        if (!_reflectionPipeline) return nil;

        description.label = @"Native BSP planar mirror";
        description.fragmentFunction = [library newFunctionWithName:@"bsp_mirror"];
        _mirrorPipeline = [device newRenderPipelineStateWithDescriptor:description error:error];
        if (!_mirrorPipeline) return nil;

        description.label = @"Native BSP baked specular";
        description.vertexFunction = [library newFunctionWithName:@"bsp_specular_vertex"];
        description.fragmentFunction = [library newFunctionWithName:@"bsp_specular"];
        _specularPipeline = [device newRenderPipelineStateWithDescriptor:description error:error];
        if (!_specularPipeline) return nil;
        description.label = @"Native BSP point specular";
        description.fragmentFunction = [library newFunctionWithName:@"bsp_point_specular"];
        _pointSpecularPipeline = [device newRenderPipelineStateWithDescriptor:description error:error];
        if (!_pointSpecularPipeline) return nil;
        description.label = @"Native BSP gel spotlight";
        description.fragmentFunction = [library newFunctionWithName:@"bsp_spot_specular"];
        _spotPipeline = [device newRenderPipelineStateWithDescriptor:description error:error];
        if (!_spotPipeline) return nil;
        description.label = @"Native BSP dynamic diffuse";
        description.fragmentFunction = [library newFunctionWithName:@"bsp_dynamic_diffuse"];
        attachment.sourceRGBBlendFactor = MTLBlendFactorOne;
        _diffusePipeline = [device newRenderPipelineStateWithDescriptor:description error:error];
        if (!_diffusePipeline) return nil;

        description.label = @"Native BSP shadow receiver";
        description.vertexFunction = [library newFunctionWithName:@"bsp_shadow_vertex"];
        description.fragmentFunction = [library newFunctionWithName:@"bsp_shadow"];
        attachment.writeMask = MTLColorWriteMaskAll;
        attachment.sourceRGBBlendFactor = MTLBlendFactorZero;
        attachment.destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceColor;
        attachment.sourceAlphaBlendFactor = MTLBlendFactorZero;
        attachment.destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
        _shadowPipeline = [device newRenderPipelineStateWithDescriptor:description error:error];
        if (!_shadowPipeline) return nil;
        if (description.stencilAttachmentPixelFormat != MTLPixelFormatInvalid) {
            MTLStencilDescriptor *stencil = [MTLStencilDescriptor new];
            stencil.stencilCompareFunction = MTLCompareFunctionEqual;
            stencil.readMask = 1;
            stencil.writeMask = 0;
            depth.frontFaceStencil = stencil;
            depth.backFaceStencil = stencil;
            _shadowRejectDepth = [device newDepthStencilStateWithDescriptor:depth];
            if (!_shadowRejectDepth) return nil;
            stencil.readMask = 3;
            depth.frontFaceStencil = stencil;
            depth.backFaceStencil = stencil;
            _albedoRejectDepth = [device newDepthStencilStateWithDescriptor:depth];
            if (!_albedoRejectDepth) return nil;
        }

        description.label = @"Native BSP transparency";
        description.vertexFunction = [library newFunctionWithName:@"bsp_additive_vertex"];
        description.fragmentFunction = [library newFunctionWithName:@"bsp_additive"];
        attachment.writeMask = MTLColorWriteMaskRed | MTLColorWriteMaskGreen | MTLColorWriteMaskBlue;
        for (unsigned mode = 0; mode < METAL_BSP_BLEND_COUNT; ++mode) {
            attachment.rgbBlendOperation = mode == METAL_BSP_BLEND_MIN ? MTLBlendOperationMin :
                mode == METAL_BSP_BLEND_MAX ? MTLBlendOperationMax :
                mode == METAL_BSP_BLEND_SUBTRACT ? MTLBlendOperationReverseSubtract : MTLBlendOperationAdd;
            attachment.sourceRGBBlendFactor = mode == METAL_BSP_BLEND_ALPHA ? MTLBlendFactorSourceAlpha :
                mode == METAL_BSP_BLEND_MULTIPLY || mode == METAL_BSP_BLEND_DOUBLE_MULTIPLY ?
                    MTLBlendFactorDestinationColor : MTLBlendFactorOne;
            attachment.destinationRGBBlendFactor = mode == METAL_BSP_BLEND_ALPHA ||
                mode == METAL_BSP_BLEND_ALPHA_MULTIPLY_ADD ? MTLBlendFactorOneMinusSourceAlpha :
                mode == METAL_BSP_BLEND_MULTIPLY ? MTLBlendFactorZero :
                mode == METAL_BSP_BLEND_DOUBLE_MULTIPLY ? MTLBlendFactorSourceColor : MTLBlendFactorOne;
            _transparentPipelines[mode] = [device newRenderPipelineStateWithDescriptor:description error:error];
            if (!_transparentPipelines[mode]) return nil;
        }
        attachment.rgbBlendOperation = MTLBlendOperationAdd;

        description.vertexFunction = [library newFunctionWithName:@"bsp_water_vertex"];
        description.label = @"Native BSP water depth";
        description.fragmentFunction = nil;
        attachment.writeMask = MTLColorWriteMaskNone;
        attachment.blendingEnabled = NO;
        _waterDepth = [device newRenderPipelineStateWithDescriptor:description error:error];
        if (!_waterDepth) return nil;

        description.label = @"Native BSP water opacity";
        description.fragmentFunction = [library newFunctionWithName:@"bsp_water_opacity"];
        attachment.writeMask = MTLColorWriteMaskAlpha;
        _waterOpacity = [device newRenderPipelineStateWithDescriptor:description error:error];
        if (!_waterOpacity) return nil;

        description.label = @"Native BSP water background";
        description.fragmentFunction = [library newFunctionWithName:@"bsp_water_background"];
        attachment.writeMask = MTLColorWriteMaskRed | MTLColorWriteMaskGreen | MTLColorWriteMaskBlue;
        attachment.blendingEnabled = YES;
        attachment.sourceRGBBlendFactor = MTLBlendFactorZero;
        attachment.destinationRGBBlendFactor = MTLBlendFactorSourceColor;
        _waterBackground = [device newRenderPipelineStateWithDescriptor:description error:error];
        if (!_waterBackground) return nil;

        description.label = @"Native BSP water reflection";
        description.fragmentFunction = [library newFunctionWithName:@"bsp_water_reflect"];
        attachment.destinationRGBBlendFactor = MTLBlendFactorOne;
        for (unsigned mask = 0; mask < 2; ++mask) {
            attachment.sourceRGBBlendFactor = mask ? MTLBlendFactorDestinationAlpha : MTLBlendFactorOne;
            _waterReflect[mask] = [device newRenderPipelineStateWithDescriptor:description error:error];
            if (!_waterReflect[mask]) return nil;
        }

        description.label = @"Native BSP fog-screen density mask";
        description.vertexFunction = [library newFunctionWithName:@"fog_screen_mask_vertex"];
        description.fragmentFunction = [library newFunctionWithName:@"fog_screen_mask"];
        attachment.writeMask = MTLColorWriteMaskAlpha;
        attachment.blendingEnabled = NO;
        _fogScreenMask = [device newRenderPipelineStateWithDescriptor:description error:error];
        if (!_fogScreenMask) return nil;

        description.label = @"Native fog-screen layer composite";
        description.vertexFunction = [library newFunctionWithName:@"fog_screen_quad"];
        description.fragmentFunction = [library newFunctionWithName:@"fog_screen_composite"];
        description.vertexDescriptor = nil;
        attachment.blendingEnabled = YES;
        for (unsigned mode = 0; mode < METAL_BSP_FOG_SCREEN_COMPOSITE_COUNT; ++mode) {
            attachment.writeMask = mode == METAL_BSP_FOG_SCREEN_TRANSMITTANCE ? MTLColorWriteMaskAlpha :
                MTLColorWriteMaskRed | MTLColorWriteMaskGreen | MTLColorWriteMaskBlue;
            attachment.sourceAlphaBlendFactor = MTLBlendFactorOneMinusDestinationAlpha;
            attachment.destinationAlphaBlendFactor = MTLBlendFactorOne;
            attachment.sourceRGBBlendFactor = mode == METAL_BSP_FOG_SCREEN_DIRECT ?
                MTLBlendFactorOne : MTLBlendFactorOneMinusDestinationAlpha;
            attachment.destinationRGBBlendFactor = mode == METAL_BSP_FOG_SCREEN_DIRECT ?
                MTLBlendFactorSourceAlpha : MTLBlendFactorOne;
            _fogScreenComposite[mode] = [device newRenderPipelineStateWithDescriptor:description error:error];
            if (!_fogScreenComposite[mode]) return nil;
        }
        MTLDepthStencilDescriptor *maskDepth = [MTLDepthStencilDescriptor new];
        maskDepth.depthCompareFunction = MTLCompareFunctionEqual;
        maskDepth.depthWriteEnabled = YES;
        _fogScreenEqualWrite = [device newDepthStencilStateWithDescriptor:maskDepth];
        maskDepth.depthCompareFunction = MTLCompareFunctionAlways;
        maskDepth.depthWriteEnabled = NO;
        _fogScreenNoDepth = [device newDepthStencilStateWithDescriptor:maskDepth];
        if (!_fogScreenEqualWrite || !_fogScreenNoDepth) return nil;
    }
    _reversedDepth = reversedDepth;
    _winding = reversedDepth ? MTLWindingClockwise : MTLWindingCounterClockwise;
    return _depth ? self : nil;
}

- (BOOL)drawOpaque:(id<MTLRenderCommandEncoder>)encoder
    stage:(enum metal_bsp_opaque_stage)stage rejectStencil:(BOOL)rejectStencil
    bakedDepth:(id<MTLDepthStencilState>)bakedDepth
    vertices:(id<MTLBuffer>)vertices indices:(id<MTLBuffer>)indices
    firstIndex:(NSUInteger)firstIndex indexCount:(NSUInteger)indexCount
    baseTexture:(id<MTLTexture>)baseTexture lightmap:(id<MTLTexture>)lightmap
    detail:(id<MTLTexture>)detail secondary:(id<MTLTexture>)secondary micro:(id<MTLTexture>)micro
    bump:(id<MTLTexture>)bump materialParams:(const float *)materialParams
    emission:(id<MTLTexture>)emission emissionParams:(const struct metal_bsp_emission *)emissionParams
    clipFromWorld:(const float *)clipFromWorld
    viewportScale:(const float *)viewportScale
{
    if (stage != METAL_BSP_BAKED_ILLUMINATION && stage != METAL_BSP_ALBEDO) return NO;
    const BOOL baked = stage == METAL_BSP_BAKED_ILLUMINATION;
    id<MTLRenderPipelineState> pipeline = baked ? _bakedPipeline : _albedoPipeline;
    id<MTLDepthStencilState> depth = baked ? (bakedDepth ?: _depth) :
        (rejectStencil ? _albedoRejectDepth : _equalDepth);
    if (!pipeline || !depth || !encoder || !vertices || !indices || !clipFromWorld ||
        vertices.length < sizeof(struct halo_bsp_mesh_vertex) || !indexCount || indexCount % 3)
        return NO;
    if (baked) {
        if (rejectStencil || !lightmap || !bump || lightmap.textureType != MTLTextureType2D ||
            bump.textureType != MTLTextureType2D || (emission && emission.textureType != MTLTextureType2D) ||
            (emissionParams && emissionParams->controls[0] && !emission)) return NO;
    } else if (!baseTexture || !detail || !secondary || !micro || baseTexture.textureType != MTLTextureType2D ||
        detail.textureType != MTLTextureType2D || secondary.textureType != MTLTextureType2D ||
        micro.textureType != MTLTextureType2D) return NO;
    NSUInteger capacity = indices.length / sizeof(uint16_t);
    if (firstIndex > capacity || indexCount > capacity - firstIndex) return NO;

    [encoder setRenderPipelineState:pipeline];
    [encoder setDepthStencilState:depth];
    if (rejectStencil) [encoder setStencilReferenceValue:0];
    [encoder setFrontFacingWinding:_winding];
    [encoder setCullMode:MTLCullModeBack];
    [encoder setDepthBias:0 slopeScale:0 clamp:0];
    [encoder setVertexBuffer:vertices offset:0 atIndex:0];
    [encoder setVertexBytes:clipFromWorld length:16 * sizeof(float) atIndex:1];
    const float noViewport[4] = {0};
    [encoder setVertexBytes:_reversedDepth && viewportScale ? viewportScale : noViewport
        length:sizeof(noViewport) atIndex:2];
    if (baked) {
        [encoder setFragmentTexture:lightmap atIndex:1];
        [encoder setFragmentTexture:bump atIndex:4];
        [encoder setFragmentTexture:emission ?: bump atIndex:6];
        const struct metal_bsp_emission noEmission = {0};
        [encoder setFragmentBytes:emissionParams ?: &noEmission length:sizeof(noEmission) atIndex:1];
    } else {
        [encoder setFragmentTexture:baseTexture atIndex:0];
        [encoder setFragmentTexture:detail atIndex:2];
        [encoder setFragmentTexture:micro atIndex:3];
        [encoder setFragmentTexture:secondary atIndex:5];
    }
    const float basic[16] = {0};
    [encoder setFragmentBytes:materialParams ?: basic length:sizeof(basic) atIndex:0];
    [encoder drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:indexCount
        indexType:MTLIndexTypeUInt16 indexBuffer:indices indexBufferOffset:firstIndex * sizeof(uint16_t)];
    return YES;
}
- (BOOL)drawFog:(id<MTLRenderCommandEncoder>)encoder
    vertices:(id<MTLBuffer>)vertices indices:(id<MTLBuffer>)indices
    firstIndex:(NSUInteger)firstIndex indexCount:(NSUInteger)indexCount
    atmospheric:(id<MTLTexture>)atmospheric planar:(id<MTLTexture>)planar
    parameters:(const struct metal_bsp_fog *)fog clipFromWorld:(const float *)clipFromWorld
    viewportScale:(const float *)viewportScale
{
    if (!_fogPipeline || !_equalDepth || !encoder || !vertices || !indices || !atmospheric || !planar ||
        !fog || !clipFromWorld || !viewportScale || atmospheric.textureType != MTLTextureType2D ||
        planar.textureType != MTLTextureType2D ||
        vertices.length < sizeof(struct halo_bsp_mesh_vertex) || !indexCount || indexCount % 3)
        return NO;
    NSUInteger capacity = indices.length / sizeof(uint16_t);
    if (firstIndex > capacity || indexCount > capacity - firstIndex) return NO;

    [encoder setRenderPipelineState:_fogPipeline];
    [encoder setDepthStencilState:_equalDepth];
    [encoder setFrontFacingWinding:_winding];
    [encoder setCullMode:MTLCullModeBack];
    [encoder setDepthBias:0 slopeScale:0 clamp:0];
    [encoder setVertexBuffer:vertices offset:0 atIndex:0];
    [encoder setVertexBytes:clipFromWorld length:16 * sizeof(float) atIndex:1];
    [encoder setVertexBytes:viewportScale length:4 * sizeof(float) atIndex:2];
    [encoder setVertexBytes:fog length:sizeof(*fog) atIndex:3];
    [encoder setFragmentBytes:fog length:sizeof(*fog) atIndex:0];
    [encoder setFragmentTexture:atmospheric atIndex:0];
    [encoder setFragmentTexture:planar atIndex:1];
    [encoder drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:indexCount
        indexType:MTLIndexTypeUInt16 indexBuffer:indices indexBufferOffset:firstIndex * sizeof(uint16_t)];
    return YES;
}
- (BOOL)drawFogScreenMask:(id<MTLRenderCommandEncoder>)encoder
    vertices:(id<MTLBuffer>)vertices indices:(id<MTLBuffer>)indices
    firstIndex:(NSUInteger)firstIndex indexCount:(NSUInteger)indexCount
    density:(id<MTLTexture>)density plane:(const float *)plane nearRatio:(float)nearRatio
    equalDepth:(BOOL)equalDepth writeDepth:(BOOL)writeDepth
    clipFromWorld:(const float *)clip viewportScale:(const float *)viewport
{
    if (!_fogScreenMask || !encoder || !vertices || !indices || !density || !plane || !clip || !viewport ||
        density.textureType != MTLTextureType2D || (!equalDepth && !writeDepth) ||
        vertices.length < sizeof(struct halo_bsp_mesh_vertex) || !indexCount || indexCount % 3)
        return NO;
    NSUInteger capacity = indices.length / sizeof(uint16_t);
    if (firstIndex > capacity || indexCount > capacity - firstIndex) return NO;
    const float params[8] = {plane[0], plane[1], plane[2], plane[3], nearRatio};
    [encoder setRenderPipelineState:_fogScreenMask];
    [encoder setDepthStencilState:equalDepth ? (writeDepth ? _fogScreenEqualWrite : _equalDepth) : _depth];
    [encoder setFrontFacingWinding:_winding];
    [encoder setCullMode:MTLCullModeBack];
    [encoder setDepthBias:0 slopeScale:0 clamp:0];
    [encoder setVertexBuffer:vertices offset:0 atIndex:0];
    [encoder setVertexBytes:clip length:16 * sizeof(float) atIndex:1];
    [encoder setVertexBytes:viewport length:4 * sizeof(float) atIndex:2];
    [encoder setVertexBytes:params length:sizeof(params) atIndex:3];
    [encoder setFragmentBytes:params length:sizeof(params) atIndex:0];
    [encoder setFragmentTexture:density atIndex:0];
    [encoder drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:indexCount
        indexType:MTLIndexTypeUInt16 indexBuffer:indices indexBufferOffset:firstIndex * sizeof(uint16_t)];
    return YES;
}

- (BOOL)drawFogScreen:(id<MTLRenderCommandEncoder>)encoder
    textures:(id<MTLTexture> const *)textures layerCount:(unsigned)layerCount
    parameters:(const struct metal_bsp_fog_screen *)params
    composite:(enum metal_bsp_fog_screen_composite)composite viewportScale:(const float *)viewport
{
    if ((unsigned)composite >= METAL_BSP_FOG_SCREEN_COMPOSITE_COUNT || !_fogScreenComposite[composite] ||
        !encoder || !textures || !params || !viewport || !layerCount || layerCount > METAL_BSP_FOG_SCREEN_LAYERS)
        return NO;
    for (unsigned i = 0; i < layerCount; ++i)
        if (!textures[i] || textures[i].textureType != MTLTextureType2D) return NO;
    [encoder setRenderPipelineState:_fogScreenComposite[composite]];
    [encoder setDepthStencilState:_fogScreenNoDepth];
    [encoder setCullMode:MTLCullModeNone];
    [encoder setDepthBias:0 slopeScale:0 clamp:0];
    [encoder setVertexBytes:viewport length:4 * sizeof(float) atIndex:2];
    [encoder setFragmentBytes:params length:sizeof(*params) atIndex:0];
    [encoder setFragmentBytes:&layerCount length:sizeof(layerCount) atIndex:1];
    for (unsigned i = 0; i < METAL_BSP_FOG_SCREEN_LAYERS; ++i)
        [encoder setFragmentTexture:textures[i < layerCount ? i : 0] atIndex:i];
    [encoder drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4];
    return YES;
}

- (BOOL)drawReflection:(id<MTLRenderCommandEncoder>)encoder
    vertices:(id<MTLBuffer>)vertices indices:(id<MTLBuffer>)indices
    firstIndex:(NSUInteger)firstIndex indexCount:(NSUInteger)indexCount
    lightmap:(id<MTLTexture>)lightmap bump:(id<MTLTexture>)bump
    normalization:(id<MTLTexture>)normalization reflection:(id<MTLTexture>)reflection
    parameters:(const struct metal_bsp_reflection *)params clipFromWorld:(const float *)clip
    viewportScale:(const float *)viewport
{
    if (!params) return NO;
    const BOOL mirror = !lightmap && params->mode == METAL_BSP_REFLECTION_PLANAR;
    id<MTLRenderPipelineState> pipeline = lightmap ? _reflectionMaskPipeline :
        (mirror ? _mirrorPipeline : _reflectionPipeline);
    if (!pipeline || !_equalDepth || !encoder || !vertices || !indices || !clip || !viewport ||
        vertices.length < sizeof(struct halo_bsp_mesh_vertex) || !indexCount || indexCount % 3)
        return NO;
    if (lightmap ? lightmap.textureType != MTLTextureType2D :
        (!bump || bump.textureType != MTLTextureType2D || !normalization ||
         normalization.textureType != MTLTextureTypeCube || !reflection ||
         reflection.textureType != (mirror ? MTLTextureType2D : MTLTextureTypeCube)))
        return NO;
    NSUInteger capacity = indices.length / sizeof(uint16_t);
    if (firstIndex > capacity || indexCount > capacity - firstIndex) return NO;

    [encoder setRenderPipelineState:pipeline];
    [encoder setDepthStencilState:_equalDepth];
    [encoder setFrontFacingWinding:_winding];
    [encoder setCullMode:MTLCullModeBack];
    [encoder setDepthBias:0 slopeScale:0 clamp:0];
    [encoder setVertexBuffer:vertices offset:0 atIndex:0];
    [encoder setVertexBytes:clip length:16 * sizeof(float) atIndex:1];
    [encoder setVertexBytes:viewport length:4 * sizeof(float) atIndex:2];
    [encoder setFragmentBytes:params length:sizeof(*params) atIndex:0];
    [encoder setFragmentTexture:lightmap ?: bump atIndex:0];
    if (!lightmap) {
        [encoder setVertexBytes:params length:sizeof(*params) atIndex:3];
        [encoder setFragmentTexture:normalization atIndex:1];
        [encoder setFragmentTexture:reflection atIndex:2];
    }
    [encoder drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:indexCount
        indexType:MTLIndexTypeUInt16 indexBuffer:indices indexBufferOffset:firstIndex * sizeof(uint16_t)];
    return YES;
}
- (BOOL)drawSpecular:(id<MTLRenderCommandEncoder>)encoder
    vertices:(id<MTLBuffer>)vertices indices:(id<MTLBuffer>)indices
    firstIndex:(NSUInteger)firstIndex indexCount:(NSUInteger)indexCount
    bump:(id<MTLTexture>)bump lightmap:(id<MTLTexture>)lightmap
    normalization:(id<MTLTexture>)normalization attenuation:(id<MTLTexture>)attenuation
    attenuationSampler:(id<MTLSamplerState>)attenuationSampler
    parameters:(const struct metal_bsp_specular *)params clipFromWorld:(const float *)clip
    viewportScale:(const float *)viewport
{
    if (!params) return NO;
    id<MTLRenderPipelineState> pipeline = nil;
    MTLTextureType lightType;
    switch (params->mode) {
        case METAL_BSP_LIGHT_BAKED: pipeline = _specularPipeline; lightType = MTLTextureType2D; break;
        case METAL_BSP_LIGHT_POINT: pipeline = _pointSpecularPipeline; lightType = MTLTextureType3D; break;
        case METAL_BSP_LIGHT_SPOT: pipeline = _spotPipeline; lightType = MTLTextureTypeCube; break;
        case METAL_BSP_LIGHT_DIFFUSE:
            if (!attenuationSampler || !attenuation || attenuation.textureType != MTLTextureType3D) return NO;
            pipeline = _diffusePipeline;
            lightType = MTLTextureTypeCube;
            break;
        default: return NO;
    }
    if (!pipeline || !_equalDepth || !encoder || !clip || !viewport ||
        !vertices || vertices.length < sizeof(struct halo_bsp_mesh_vertex) ||
        !indices || !indexCount || indexCount % 3 ||
        !bump || bump.textureType != MTLTextureType2D ||
        !lightmap || lightmap.textureType != lightType ||
        !normalization || normalization.textureType != MTLTextureTypeCube)
        return NO;
    NSUInteger capacity = indices.length / sizeof(uint16_t);
    if (firstIndex > capacity || indexCount > capacity - firstIndex) return NO;

    [encoder setRenderPipelineState:pipeline];
    [encoder setDepthStencilState:_equalDepth];
    [encoder setFrontFacingWinding:_winding];
    [encoder setCullMode:MTLCullModeBack];
    [encoder setDepthBias:0 slopeScale:0 clamp:0];
    [encoder setVertexBuffer:vertices offset:0 atIndex:0];
    [encoder setVertexBytes:clip length:16 * sizeof(float) atIndex:1];
    [encoder setVertexBytes:viewport length:4 * sizeof(float) atIndex:2];
    [encoder setVertexBytes:params length:sizeof(*params) atIndex:3];
    [encoder setFragmentBytes:params length:sizeof(*params) atIndex:0];
    [encoder setFragmentTexture:bump atIndex:0];
    [encoder setFragmentTexture:lightmap atIndex:1];
    [encoder setFragmentTexture:normalization atIndex:2];
    if (params->mode == METAL_BSP_LIGHT_DIFFUSE) {
        [encoder setFragmentTexture:attenuation atIndex:3];
        [encoder setFragmentSamplerState:attenuationSampler atIndex:0];
    }
    [encoder drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:indexCount
        indexType:MTLIndexTypeUInt16 indexBuffer:indices indexBufferOffset:firstIndex * sizeof(uint16_t)];
    return YES;
}

- (BOOL)drawShadow:(id<MTLRenderCommandEncoder>)encoder
    vertices:(id<MTLBuffer>)vertices indices:(id<MTLBuffer>)indices
    firstIndex:(NSUInteger)firstIndex indexCount:(NSUInteger)indexCount
    shadowMap:(id<MTLTexture>)map cornerFade:(id<MTLTexture>)fade rejectStencil:(BOOL)rejectStencil
    parameters:(const struct metal_bsp_shadow *)params clipFromWorld:(const float *)clip
    viewportScale:(const float *)viewport
{
    id<MTLDepthStencilState> depth = rejectStencil ? _shadowRejectDepth : _equalDepth;
    if (!_shadowPipeline || !depth || !encoder || !vertices || !indices || !params || !clip || !viewport ||
        !map || !fade || map.textureType != MTLTextureType2D || fade.textureType != MTLTextureType2D ||
        vertices.length < sizeof(struct halo_bsp_mesh_vertex) || !indexCount || indexCount % 3)
        return NO;
    NSUInteger capacity = indices.length / sizeof(uint16_t);
    if (firstIndex > capacity || indexCount > capacity - firstIndex) return NO;

    [encoder setRenderPipelineState:_shadowPipeline];
    [encoder setDepthStencilState:depth];
    [encoder setStencilReferenceValue:0];
    [encoder setFrontFacingWinding:_winding];
    [encoder setCullMode:MTLCullModeBack];
    [encoder setDepthBias:0 slopeScale:0 clamp:0];
    [encoder setVertexBuffer:vertices offset:0 atIndex:0];
    [encoder setVertexBytes:clip length:16 * sizeof(float) atIndex:1];
    [encoder setVertexBytes:viewport length:4 * sizeof(float) atIndex:2];
    [encoder setVertexBytes:params length:sizeof(*params) atIndex:3];
    [encoder setFragmentBytes:params length:sizeof(*params) atIndex:0];
    [encoder setFragmentTexture:map atIndex:0];
    [encoder setFragmentTexture:fade atIndex:1];
    [encoder drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:indexCount
        indexType:MTLIndexTypeUInt16 indexBuffer:indices indexBufferOffset:firstIndex * sizeof(uint16_t)];
    return YES;
}
- (BOOL)drawAdditive:(id<MTLRenderCommandEncoder>)encoder
    vertices:(id<MTLBuffer>)vertices indices:(id<MTLBuffer>)indices
    firstIndex:(NSUInteger)firstIndex indexCount:(NSUInteger)indexCount
    maps:(id<MTLTexture> const *)maps samplers:(id<MTLSamplerState> const *)samplers
    parameters:(const struct metal_bsp_additive *)params clipFromWorld:(const float *)clip
    viewportScale:(const float *)viewport
{
    if (!params || params->blend >= METAL_BSP_BLEND_COUNT || !_transparentPipelines[params->blend] ||
        !encoder || !vertices || !indices || !clip || !viewport || !maps || !samplers ||
        vertices.length < sizeof(struct halo_bsp_mesh_vertex) || !indexCount || indexCount % 3)
        return NO;
    NSUInteger capacity = indices.length / sizeof(uint16_t);
    if (firstIndex > capacity || indexCount > capacity - firstIndex) return NO;
    for (unsigned i = 0; i < 4; ++i)
        if (!maps[i] || !samplers[i] || maps[i].textureType != MTLTextureType2D) return NO;
    [encoder setRenderPipelineState:_transparentPipelines[params->blend]];
    [encoder setFrontFacingWinding:_winding];
    [encoder setCullMode:params->shield[0] || params->two_sided ? MTLCullModeNone : MTLCullModeBack];
    [encoder setVertexBuffer:vertices offset:0 atIndex:0];
    [encoder setVertexBytes:clip length:16 * sizeof(float) atIndex:1];
    [encoder setVertexBytes:viewport length:4 * sizeof(float) atIndex:2];
    [encoder setVertexBytes:params length:sizeof(*params) atIndex:3];
    [encoder setFragmentBytes:params length:sizeof(*params) atIndex:0];
    [encoder setFragmentTextures:maps withRange:NSMakeRange(0, 4)];
    [encoder setFragmentSamplerStates:samplers withRange:NSMakeRange(0, 4)];
    [encoder drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:indexCount
        indexType:MTLIndexTypeUInt16 indexBuffer:indices indexBufferOffset:firstIndex * sizeof(uint16_t)];
    return YES;
}
- (BOOL)drawWater:(id<MTLRenderCommandEncoder>)encoder
    vertices:(id<MTLBuffer>)vertices indices:(id<MTLBuffer>)indices
    firstIndex:(NSUInteger)firstIndex indexCount:(NSUInteger)indexCount
    base:(id<MTLTexture>)base ripple:(id<MTLTexture>)ripple
    normal:(id<MTLTexture>)normal reflection:(id<MTLTexture>)reflection
    parameters:(const struct metal_bsp_water *)params clipFromWorld:(const float *)clip
    viewportScale:(const float *)viewport
{
    if (!_waterDepth || !encoder || !vertices || !indices || !params || !clip || !viewport ||
        vertices.length < sizeof(struct halo_bsp_mesh_vertex) || !indexCount || indexCount % 3)
        return NO;
    NSUInteger capacity = indices.length / sizeof(uint16_t);
    if (firstIndex > capacity || indexCount > capacity - firstIndex) return NO;
    if (!params->depth_only &&
        (!ripple || ripple.textureType != MTLTextureType2D ||
         !reflection || reflection.textureType != MTLTextureTypeCube ||
         ((params->alpha_mask || params->background) && (!base || base.textureType != MTLTextureType2D)) ||
         (params->alpha_mask && (!normal || normal.textureType != MTLTextureTypeCube))))
        return NO;

    [encoder setFrontFacingWinding:_winding];
    [encoder setCullMode:MTLCullModeNone];
    [encoder setVertexBuffer:vertices offset:0 atIndex:0];
    [encoder setVertexBytes:clip length:16 * sizeof(float) atIndex:1];
    [encoder setVertexBytes:viewport length:4 * sizeof(float) atIndex:2];
    [encoder setVertexBytes:params length:sizeof(*params) atIndex:3];
    [encoder setFragmentBytes:params length:sizeof(*params) atIndex:0];
    [encoder setFragmentTexture:base atIndex:0];
    [encoder setFragmentTexture:ripple atIndex:1];
    [encoder setFragmentTexture:normal atIndex:2];
    [encoder setFragmentTexture:reflection atIndex:3];

    id<MTLRenderPipelineState> passes[3];
    unsigned pass_count = 0;
    if (params->depth_only) {
        passes[pass_count++] = _waterDepth;
    } else {
        if (params->alpha_mask) passes[pass_count++] = _waterOpacity;
        if (params->background) passes[pass_count++] = _waterBackground;
        passes[pass_count++] = _waterReflect[params->alpha_mask != 0];
    }
    for (unsigned i = 0; i < pass_count; ++i) {
        [encoder setRenderPipelineState:passes[i]];
        [encoder drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:indexCount
            indexType:MTLIndexTypeUInt16 indexBuffer:indices indexBufferOffset:firstIndex * sizeof(uint16_t)];
    }
    return YES;
}
@end
