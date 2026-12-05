/* D3D-independent Metal adapter for a basic opaque baked-light material.
 * A configured instance is tied to the render pass's formats/sample count. */
#ifndef HALO_METAL_BSP_OPAQUE_H
#define HALO_METAL_BSP_OPAQUE_H
#import <Metal/Metal.h>
#include <stdint.h>

@interface HaloMetalBspOpaque : NSObject
- (instancetype)init NS_UNAVAILABLE;
- (instancetype)initWithDevice:(id<MTLDevice>)device
    colorFormat:(MTLPixelFormat)colorFormat depthFormat:(MTLPixelFormat)depthFormat
    sampleCount:(NSUInteger)sampleCount reversedDepth:(BOOL)reversedDepth error:(NSError **)error;

/* clipFromWorld is a column-major Metal clip transform. Textures are normalized
 * 2D color textures. Indices must already be validated against the mesh. */
- (BOOL)draw:(id<MTLRenderCommandEncoder>)encoder
    vertices:(id<MTLBuffer>)vertices indices:(id<MTLBuffer>)indices
    firstIndex:(NSUInteger)firstIndex indexCount:(NSUInteger)indexCount
    baseTexture:(id<MTLTexture>)baseTexture lightmap:(id<MTLTexture>)lightmap
    detail:(id<MTLTexture>)detail secondary:(id<MTLTexture>)secondary micro:(id<MTLTexture>)micro
    bump:(id<MTLTexture>)bump materialParams:(const float *)materialParams clipFromWorld:(const float *)clipFromWorld
    viewportScale:(const float *)viewportScale;
@end
#endif
