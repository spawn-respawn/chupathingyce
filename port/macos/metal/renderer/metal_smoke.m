/* Opt-in, offscreen Metal bring-up test. No game data or window required. */
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <stdio.h>
#include "../../../../games/halo/structures/native_bsp_mesh.h"

/* Build selection is enforced by generate_macos_metal_build; this executable
   is never linked into halo, even when the development flag is enabled. */

static id<MTLRenderPipelineState> make_pipeline(id<MTLDevice> device)
{
    NSString *source = @"#include <metal_stdlib>\n"
        "using namespace metal;\n"
        "struct MeshVertex { float3 position [[attribute(0)]]; float2 uv [[attribute(1)]]; };\n"
        "struct RasterVertex { float4 position [[position]]; float2 uv; };\n"
        "vertex RasterVertex smoke_vertex(MeshVertex in [[stage_in]]) {\n"
        "  return { float4(in.position, 1), in.uv };\n"
        "}\n"
        "fragment float4 smoke_fragment(RasterVertex in [[stage_in]]) {\n"
        "  return float4(in.uv, 0.75, 1);\n"
        "}\n";
    NSError *error = nil;
    id<MTLLibrary> library = [device newLibraryWithSource:source options:nil error:&error];
    if (!library) {
        fprintf(stderr, "Metal shader compilation failed: %s\n", error.description.UTF8String);
        return nil;
    }
    MTLRenderPipelineDescriptor *description = [MTLRenderPipelineDescriptor new];
    description.vertexFunction = [library newFunctionWithName:@"smoke_vertex"];
    description.fragmentFunction = [library newFunctionWithName:@"smoke_fragment"];
    description.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm;
    MTLVertexDescriptor *layout = [MTLVertexDescriptor vertexDescriptor];
    layout.attributes[0].format = MTLVertexFormatFloat3;
    layout.attributes[0].offset = offsetof(struct halo_bsp_mesh_vertex, position);
    layout.attributes[1].format = MTLVertexFormatFloat2;
    layout.attributes[1].offset = offsetof(struct halo_bsp_mesh_vertex, uv);
    layout.layouts[0].stride = sizeof(struct halo_bsp_mesh_vertex);
    description.vertexDescriptor = layout;
    id<MTLRenderPipelineState> pipeline = [device newRenderPipelineStateWithDescriptor:description error:&error];
    if (!pipeline)
        fprintf(stderr, "Metal pipeline creation failed: %s\n", error.description.UTF8String);
    return pipeline;
}

static BOOL render_and_check(id<MTLDevice> device, id<MTLRenderPipelineState> pipeline)
{
    /* A synthetic normalized BSP material: vertex zero is unused and the
       selected surface is not the first in the BSP. All UVs are (0.25, 0.5).
       macOS is little-endian, like these float/packed-vector records. */
    static const uint32_t payload[4][8] = {
        {0},
        {0xbf800000, 0xbf800000, 0, 0, 0, 0, 0x3e800000, 0x3f000000},
        {0x40400000, 0xbf800000, 0, 0, 0, 0, 0x3e800000, 0x3f000000},
        {0xbf800000, 0x40400000, 0, 0, 0, 0, 0x3e800000, 0x3f000000},
    };
    static const uint16_t surfaces[2][3] = {{0,0,0}, {1,2,3}};
    const struct halo_bsp_mesh_source source = {
        .vertex_data = payload, .vertex_bytes = sizeof(payload), .vertex_count = 4,
        .surfaces = surfaces, .surface_bytes = sizeof(surfaces), .surface_count = 2,
        .first_surface = 1, .material_surface_count = 1,
    };
    struct halo_bsp_mesh_vertex vertices[4];
    uint16_t indices[3];
    if (!halo_bsp_mesh_compile(&source, vertices, 4, indices, 3)) {
        fprintf(stderr, "BSP mesh compilation failed\n");
        return NO;
    }
    id<MTLBuffer> vertex_buffer = [device newBufferWithBytes:vertices length:sizeof(vertices)
        options:MTLResourceStorageModeShared];
    id<MTLBuffer> index_buffer = [device newBufferWithBytes:indices length:sizeof(indices)
        options:MTLResourceStorageModeShared];
    const NSUInteger width = 16, height = 16, row_bytes = 64;
    MTLTextureDescriptor *description = [MTLTextureDescriptor
        texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm
        width:width height:height mipmapped:NO];
    description.storageMode = MTLStorageModePrivate;
    description.usage = MTLTextureUsageRenderTarget;
    id<MTLTexture> texture = [device newTextureWithDescriptor:description];
    id<MTLBuffer> readback = [device newBufferWithLength:row_bytes * height
        options:MTLResourceStorageModeShared];
    id<MTLCommandQueue> queue = [device newCommandQueue];
    id<MTLCommandBuffer> command = [queue commandBuffer];
    if (!vertex_buffer || !index_buffer || !texture || !readback || !command) {
        fprintf(stderr, "Metal resource allocation failed\n");
        return NO;
    }
    MTLRenderPassDescriptor *pass = [MTLRenderPassDescriptor renderPassDescriptor];
    pass.colorAttachments[0].texture = texture;
    pass.colorAttachments[0].loadAction = MTLLoadActionClear;
    pass.colorAttachments[0].storeAction = MTLStoreActionStore;
    id<MTLRenderCommandEncoder> render = [command renderCommandEncoderWithDescriptor:pass];
    if (!render) return NO;
    [render setRenderPipelineState:pipeline];
    [render setVertexBuffer:vertex_buffer offset:0 atIndex:0];
    [render drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:3
        indexType:MTLIndexTypeUInt16 indexBuffer:index_buffer indexBufferOffset:0];
    [render endEncoding];
    id<MTLBlitCommandEncoder> blit = [command blitCommandEncoder];
    if (!blit) return NO;
    [blit copyFromTexture:texture sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0,0,0)
        sourceSize:MTLSizeMake(width,height,1) toBuffer:readback destinationOffset:0
        destinationBytesPerRow:row_bytes destinationBytesPerImage:row_bytes * height];
    [blit endEncoding];
    dispatch_semaphore_t complete = dispatch_semaphore_create(0);
    [command addCompletedHandler:^(id<MTLCommandBuffer> finished) {
        (void)finished;
        dispatch_semaphore_signal(complete);
    }];
    [command commit];
    if (dispatch_semaphore_wait(complete, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC))) {
        fprintf(stderr, "Metal smoke test timed out\n");
        return NO;
    }
    if (command.status != MTLCommandBufferStatusCompleted) {
        fprintf(stderr, "Metal command failed: %s\n", command.error.description.UTF8String);
        return NO;
    }
    const unsigned char *bytes = readback.contents;
    if (!bytes) {
        fprintf(stderr, "Metal readback buffer is not CPU-accessible\n");
        return NO;
    }
    const unsigned char *pixel = bytes + 8 * row_bytes + 8 * 4;
    if (pixel[0] < 190 || pixel[0] > 192 || pixel[1] < 127 ||
        pixel[1] > 129 || pixel[2] < 63 || pixel[2] > 65 || pixel[3] != 255) {
        fprintf(stderr, "Metal readback did not match the rendered color\n");
        return NO;
    }
    return YES;
}

int main(void)
{
    @autoreleasepool {
        id<MTLDevice> device = MTLCreateSystemDefaultDevice();
        if (!device) {
            fprintf(stderr, "No Metal device available\n");
            return 1;
        }
        id<MTLRenderPipelineState> pipeline = make_pipeline(device);
        if (!pipeline || !render_and_check(device, pipeline)) return 1;
        printf("Metal smoke test passed on %s (BSP mesh, indexed draw, GPU readback)\n", device.name.UTF8String);
        return 0;
    }
}
