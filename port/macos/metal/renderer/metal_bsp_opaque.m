#import "metal_bsp_opaque.h"
#import <Foundation/Foundation.h>
#include "../../../../games/halo/structures/native_bsp_mesh.h"

@implementation HaloMetalBspOpaque
{
    id<MTLRenderPipelineState> _pipeline;
    id<MTLDepthStencilState> _depth;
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
        "vertex Varying bsp_vertex(Vertex in [[stage_in]], constant float4x4 &clip [[buffer(1)]],\n"
        "                          constant float4 &viewport [[buffer(2)]]) {\n"
        "  float4 p;\n"
        "  if (viewport.z > 0) {\n"
        "    for (uint i = 0; i < 4; ++i) p[i] = dot(in.world, clip[i].xyz) + clip[i].w;\n"
        "    p.xyz = (p.xyz * viewport.xyz + float3(0.5, 0.5, 0) * p.w) / viewport.xyz;\n"
        "    p.z = p.w - p.z;\n"
        "  } else p = clip * float4(in.world, 1);\n"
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
@end
