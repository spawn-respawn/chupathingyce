#import "metal_bsp_opaque.h"
#import <Foundation/Foundation.h>
#include "../../../../games/halo/structures/native_bsp_mesh.h"

_Static_assert(sizeof(struct metal_bsp_fog) == 6 * 4 * sizeof(float), "MSL Fog layout");

_Static_assert(sizeof(struct metal_bsp_reflection) == 6 * 16, "MSL Reflection layout");

@implementation HaloMetalBspOpaque
{
    id<MTLRenderPipelineState> _pipeline;
    id<MTLDepthStencilState> _depth;
    id<MTLRenderPipelineState> _fogPipeline;
    id<MTLDepthStencilState> _equalDepth;
    id<MTLRenderPipelineState> _reflectionMaskPipeline, _reflectionPipeline, _mirrorPipeline;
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

    /* Base × baked RGB for the smoke fixture, or the stock environment combiner. */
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
        "fragment float4 bsp_opaque(Varying in [[stage_in]],\n"
        "  texture2d<float> base [[texture(0)]], texture2d<float> light [[texture(1)]],\n"
        "  texture2d<float> detail [[texture(2)]], texture2d<float> micro [[texture(3)]],\n"
        "  texture2d<float> bump [[texture(4)]], texture2d<float> secondary [[texture(5)]], constant float4 *params [[buffer(0)]]) {\n"
        "  constexpr sampler baseSampler(address::repeat, filter::linear, mip_filter::linear);\n"
        "  constexpr sampler lightSampler(address::clamp_to_edge, filter::linear, mip_filter::linear);\n"
        "  float4 color = base.sample(baseSampler, in.uv);\n"
        "  float3 baked = light.sample(lightSampler, in.lightUV).rgb;\n"
        "  if (params[3].w > 0) {\n"
        "    float4 primary = detail.sample(baseSampler, in.uv * params[0].xy);\n"
        "    float4 alternate = secondary.sample(baseSampler, in.uv * params[3].xy);\n"
        "    float weight = params[3].z > 0 ? color.a : alternate.a;\n"
        "    float4 detailBlend = mix(alternate, primary, weight);\n"
        "    float4 fine = micro.sample(baseSampler, in.uv * params[0].zw);\n"
        "    float4 surface = bump.sample(baseSampler, in.uv * params[1].xy);\n"
        /* Replace the legacy normalization cube with an analytic direction. */
        "    float3 direction = in.incident * rsqrt(max(dot(in.incident, in.incident), 1e-12f));\n"
        "    float incident = saturate(dot(2 * surface.rgb - 1, direction));\n"
        "    float transfer = mix(1.0f, incident, in.incidentWeight);\n"
        "    baked = round(saturate(baked * params[2].rgb * transfer) * 255) / 255;\n"
        "    color.rgb = saturate(2 * color.rgb * detailBlend.rgb);\n"
        "    color.rgb = saturate(2 * color.rgb * fine.rgb);\n"
        "    color.a = surface.a * (params[3].z > 0 ? detailBlend.a : color.a * detailBlend.a) * fine.a;\n"
        "  }\n"
        "  return float4(color.rgb * baked, params[3].w > 0 ? color.a : 1);\n"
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
    description.label = @"Native opaque baked-light BSP";
    description.vertexFunction = [library newFunctionWithName:@"bsp_vertex"];
    description.fragmentFunction = [library newFunctionWithName:@"bsp_opaque"];
    description.vertexDescriptor = layout;
    description.colorAttachments[0].pixelFormat = colorFormat;
    description.depthAttachmentPixelFormat = depthFormat;
    if (depthFormat == MTLPixelFormatDepth32Float_Stencil8)
        description.stencilAttachmentPixelFormat = depthFormat;
    description.rasterSampleCount = sampleCount;
    _pipeline = [device newRenderPipelineStateWithDescriptor:description error:error];
    if (!_pipeline) return nil;
    MTLDepthStencilDescriptor *depth = [MTLDepthStencilDescriptor new];
    depth.depthCompareFunction = reversedDepth ? MTLCompareFunctionGreaterEqual : MTLCompareFunctionLessEqual;
    depth.depthWriteEnabled = YES;
    _depth = [device newDepthStencilStateWithDescriptor:depth];
    if (sampleCount == 1) {
        description.label = @"Native BSP atmospheric and planar fog";
        description.vertexFunction = [library newFunctionWithName:@"bsp_fog_vertex"];
        description.fragmentFunction = [library newFunctionWithName:@"bsp_fog"];
        MTLRenderPipelineColorAttachmentDescriptor *attachment = description.colorAttachments[0];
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
    }
    _reversedDepth = reversedDepth;
    _winding = reversedDepth ? MTLWindingClockwise : MTLWindingCounterClockwise;
    return _depth ? self : nil;
}

- (BOOL)draw:(id<MTLRenderCommandEncoder>)encoder
    vertices:(id<MTLBuffer>)vertices indices:(id<MTLBuffer>)indices
    firstIndex:(NSUInteger)firstIndex indexCount:(NSUInteger)indexCount
    baseTexture:(id<MTLTexture>)baseTexture lightmap:(id<MTLTexture>)lightmap
    detail:(id<MTLTexture>)detail secondary:(id<MTLTexture>)secondary micro:(id<MTLTexture>)micro
    bump:(id<MTLTexture>)bump materialParams:(const float *)materialParams clipFromWorld:(const float *)clipFromWorld
    viewportScale:(const float *)viewportScale
{
    if (!encoder || !vertices || !indices || !baseTexture || !lightmap || !clipFromWorld ||
        baseTexture.textureType != MTLTextureType2D || lightmap.textureType != MTLTextureType2D ||
        vertices.length < sizeof(struct halo_bsp_mesh_vertex) || !indexCount || indexCount % 3)
        return NO;
    NSUInteger capacity = indices.length / sizeof(uint16_t);
    if (firstIndex > capacity || indexCount > capacity - firstIndex) return NO;

    [encoder setRenderPipelineState:_pipeline];
    [encoder setDepthStencilState:_depth];
    [encoder setFrontFacingWinding:_winding];
    [encoder setCullMode:MTLCullModeBack];
    [encoder setDepthBias:0 slopeScale:0 clamp:0];
    [encoder setVertexBuffer:vertices offset:0 atIndex:0];
    [encoder setVertexBytes:clipFromWorld length:16 * sizeof(float) atIndex:1];
    const float noViewport[4] = {0};
    [encoder setVertexBytes:_reversedDepth && viewportScale ? viewportScale : noViewport
        length:sizeof(noViewport) atIndex:2];
    [encoder setFragmentTexture:baseTexture atIndex:0];
    [encoder setFragmentTexture:lightmap atIndex:1];
    [encoder setFragmentTexture:detail ?: baseTexture atIndex:2];
    [encoder setFragmentTexture:micro ?: baseTexture atIndex:3];
    [encoder setFragmentTexture:bump ?: baseTexture atIndex:4];
    [encoder setFragmentTexture:secondary ?: baseTexture atIndex:5];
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
@end
