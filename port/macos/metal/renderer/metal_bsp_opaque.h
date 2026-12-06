/* D3D-independent Metal adapter for a basic opaque baked-light material.
 * A configured instance is tied to the render pass's formats/sample count. */
#ifndef HALO_METAL_BSP_OPAQUE_H
#define HALO_METAL_BSP_OPAQUE_H
/* World-space density coordinates and byte-quantized fog color/weights. */
struct metal_bsp_fog {
	float coordinates[3][4];
	float atmosphere[4]; /* RGB and eye-height factor */
	float planar[4];     /* RGB */
	float density[4];    /* atmosphere, atmosphere at eye, planar away from eye, planar at eye */
};

enum metal_bsp_reflection_mode {
	METAL_BSP_REFLECTION_BUMPED = 0,
	METAL_BSP_REFLECTION_FLAT,
	METAL_BSP_REFLECTION_RADIOSITY,
	METAL_BSP_REFLECTION_PLANAR,
};

/* Five float4s and one uint4, matching the shader's constant layout. */
struct metal_bsp_reflection {
	float eye[4]; /* For planar mirrors, XYZ holds the unquantized facing vector. */
	float facing[4];
	float perpendicular[4], parallel[4];
	float uv[4]; /* Scale X/Y, then offset X/Y before scaling. */
	unsigned mode, has_bump, mask_with_bump, reserved;
};

struct metal_bsp_shadow {
	float projection[5][4]; /* Shadow UV, fade UV, then world-space up. */
	float color[4];         /* Authored, byte-quantized shadow color. */
};

struct metal_bsp_additive {
	float uv[4][2][4], fog[3][4];
	float weight[4]; /* Atmospheric density, eye planar density, planar density, animation fade. */
	float facing[4]; /* Camera forward and whether the fog/facing fade stage is active. */
	float shield[4]; /* Enabled, blue constant, alpha constant, padding. */
	float tint[4]; /* Shield's final RGB tint. */
};

struct metal_bsp_water {
	float eye[4], ripple[4], fog[4]; /* Ripple scale/offset, atmospheric distance plane. */
	float tint[4], opacity[4]; /* Parallel/perpendicular opacity, mip bias, fog enable. */
	unsigned alpha_mask, background, depth_only, write_depth;
};

#ifdef __OBJC__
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
- (BOOL)drawFog:(id<MTLRenderCommandEncoder>)encoder
    vertices:(id<MTLBuffer>)vertices indices:(id<MTLBuffer>)indices
    firstIndex:(NSUInteger)firstIndex indexCount:(NSUInteger)indexCount
    atmospheric:(id<MTLTexture>)atmospheric planar:(id<MTLTexture>)planar
    parameters:(const struct metal_bsp_fog *)fog clipFromWorld:(const float *)clipFromWorld
    viewportScale:(const float *)viewportScale;
/* A non-null lightmap selects the alpha-only mask pass. */
- (BOOL)drawReflection:(id<MTLRenderCommandEncoder>)encoder
    vertices:(id<MTLBuffer>)vertices indices:(id<MTLBuffer>)indices
    firstIndex:(NSUInteger)firstIndex indexCount:(NSUInteger)indexCount
    lightmap:(id<MTLTexture>)lightmap bump:(id<MTLTexture>)bump
    normalization:(id<MTLTexture>)normalization reflection:(id<MTLTexture>)reflection
    parameters:(const struct metal_bsp_reflection *)params clipFromWorld:(const float *)clip
    viewportScale:(const float *)viewport;
- (BOOL)drawShadow:(id<MTLRenderCommandEncoder>)encoder
    vertices:(id<MTLBuffer>)vertices indices:(id<MTLBuffer>)indices
    firstIndex:(NSUInteger)firstIndex indexCount:(NSUInteger)indexCount
    shadowMap:(id<MTLTexture>)map cornerFade:(id<MTLTexture>)fade rejectStencil:(BOOL)rejectStencil
    parameters:(const struct metal_bsp_shadow *)params clipFromWorld:(const float *)clip
    viewportScale:(const float *)viewport;
- (BOOL)drawAdditive:(id<MTLRenderCommandEncoder>)encoder
    vertices:(id<MTLBuffer>)vertices indices:(id<MTLBuffer>)indices
    firstIndex:(NSUInteger)firstIndex indexCount:(NSUInteger)indexCount
    maps:(id<MTLTexture> const *)maps samplers:(id<MTLSamplerState> const *)samplers
    parameters:(const struct metal_bsp_additive *)params clipFromWorld:(const float *)clip
    viewportScale:(const float *)viewport;
- (BOOL)drawWater:(id<MTLRenderCommandEncoder>)encoder
    vertices:(id<MTLBuffer>)vertices indices:(id<MTLBuffer>)indices
    firstIndex:(NSUInteger)firstIndex indexCount:(NSUInteger)indexCount
    base:(id<MTLTexture>)base ripple:(id<MTLTexture>)ripple
    normal:(id<MTLTexture>)normal reflection:(id<MTLTexture>)reflection
    parameters:(const struct metal_bsp_water *)params clipFromWorld:(const float *)clip
    viewportScale:(const float *)viewport;
@end
#endif /* __OBJC__ */
#endif
