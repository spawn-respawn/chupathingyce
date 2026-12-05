#import "metal_bsp_opaque.h"
#import <Foundation/Foundation.h>
#include "../../../../games/halo/structures/native_bsp_mesh.h"

@implementation HaloMetalBspOpaque
{
    id<MTLRenderPipelineState> _pipeline;
    id<MTLDepthStencilState> _depth;
    MTLWinding _winding;
}

- (instancetype)initWithDevice:(id<MTLDevice>)device
    colorFormat:(MTLPixelFormat)colorFormat depthFormat:(MTLPixelFormat)depthFormat
    sampleCount:(NSUInteger)sampleCount reversedDepth:(BOOL)reversedDepth error:(NSError **)error
{
    self = [super init];
    if (!self || !device || depthFormat == MTLPixelFormatInvalid ||
        ![device supportsTextureSampleCount:sampleCount]) return nil;

    /* This variant implements only opaque base color modulated by baked RGB.
       It does not approximate unsupported Halo combiner variants implicitly. */
    NSString *source = @"#include <metal_stdlib>\n"
        "using namespace metal;\n"
        "struct Vertex { float3 world [[attribute(0)]]; float2 uv [[attribute(1)]];\n"
        "  float2 lightUV [[attribute(2)]]; };\n"
        "struct Varying { float4 position [[position]]; float2 uv; float2 lightUV; };\n"
        "vertex Varying bsp_vertex(Vertex in [[stage_in]], constant float4x4 &clip [[buffer(1)]]) {\n"
        "  return { clip * float4(in.world, 1), in.uv, in.lightUV };\n"
        "}\n"
        "fragment float4 bsp_opaque(Varying in [[stage_in]],\n"
        "  texture2d<float> base [[texture(0)]], texture2d<float> light [[texture(1)]]) {\n"
        "  constexpr sampler baseSampler(address::repeat, filter::linear, mip_filter::linear);\n"
        "  constexpr sampler lightSampler(address::clamp_to_edge, filter::linear, mip_filter::linear);\n"
        "  return float4(base.sample(baseSampler, in.uv).rgb * light.sample(lightSampler, in.lightUV).rgb, 1);\n"
        "}\n";
    id<MTLLibrary> library = [device newLibraryWithSource:source options:nil error:error];
    if (!library) return nil;

    MTLVertexDescriptor *layout = [MTLVertexDescriptor vertexDescriptor];
    layout.attributes[0].format = MTLVertexFormatFloat3;
    layout.attributes[0].offset = offsetof(struct halo_bsp_mesh_vertex, position);
    layout.attributes[1].format = MTLVertexFormatFloat2;
    layout.attributes[1].offset = offsetof(struct halo_bsp_mesh_vertex, uv);
    layout.attributes[2].format = MTLVertexFormatFloat2;
    layout.attributes[2].offset = offsetof(struct halo_bsp_mesh_vertex, lightmap_uv);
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
    _winding = reversedDepth ? MTLWindingClockwise : MTLWindingCounterClockwise;
    return _depth ? self : nil;
}

- (BOOL)draw:(id<MTLRenderCommandEncoder>)encoder
    vertices:(id<MTLBuffer>)vertices indices:(id<MTLBuffer>)indices
    firstIndex:(NSUInteger)firstIndex indexCount:(NSUInteger)indexCount
    baseTexture:(id<MTLTexture>)baseTexture lightmap:(id<MTLTexture>)lightmap
    clipFromWorld:(const float *)clipFromWorld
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
    [encoder setFragmentTexture:baseTexture atIndex:0];
    [encoder setFragmentTexture:lightmap atIndex:1];
    [encoder drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:indexCount
        indexType:MTLIndexTypeUInt16 indexBuffer:indices indexBufferOffset:firstIndex * sizeof(uint16_t)];
    return YES;
}
@end
