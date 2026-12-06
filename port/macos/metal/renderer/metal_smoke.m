/* Opt-in, offscreen Metal bring-up test. No game data or window required. */
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <stdio.h>
#include <string.h>
#import "metal_bsp_opaque.h"
#include "metal_world_schedule.h"
#include "../../../../games/halo/structures/native_bsp_mesh.h"

/* Build selection is enforced by generate_macos_metal_build; this executable
   is never linked into halo, even when the development flag is enabled. */

static id<MTLTexture> material_texture(id<MTLDevice> device, const unsigned char pixels[8])
{
    MTLTextureDescriptor *description = [MTLTextureDescriptor
        texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm width:2 height:1 mipmapped:NO];
    description.storageMode = MTLStorageModeShared;
    description.usage = MTLTextureUsageShaderRead;
    id<MTLTexture> texture = [device newTextureWithDescriptor:description];
    [texture replaceRegion:MTLRegionMake2D(0,0,2,1) mipmapLevel:0 withBytes:pixels bytesPerRow:8];
    return texture;
}

static id<MTLTexture> solid_cube(id<MTLDevice> device, const unsigned char rgba[4])
{
    MTLTextureDescriptor *description = [MTLTextureDescriptor
        textureCubeDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm size:1 mipmapped:NO];
    description.storageMode = MTLStorageModeShared;
    description.usage = MTLTextureUsageShaderRead;
    id<MTLTexture> texture = [device newTextureWithDescriptor:description];
    for (NSUInteger face = 0; face < 6; ++face)
        [texture replaceRegion:MTLRegionMake2D(0,0,1,1) mipmapLevel:0 slice:face
            withBytes:rgba bytesPerRow:4 bytesPerImage:4];
    return texture;
}

enum smoke_pass { SMOKE_OPAQUE, SMOKE_FOG, SMOKE_REFLECTION, SMOKE_MIRROR,
    SMOKE_SHADOW, SMOKE_STENCIL_REJECT, SMOKE_ADDITIVE, SMOKE_SHIELD, SMOKE_WATER,
    SMOKE_SPECULAR, SMOKE_POINT_SPECULAR, SMOKE_OPAQUE_VARIANT, SMOKE_SPOT, SMOKE_DIFFUSE,
    SMOKE_CUTOUT, SMOKE_EMISSION, SMOKE_ALPHA_BLEND,
    SMOKE_FOG_SCREEN_TRANSMITTANCE, SMOKE_FOG_SCREEN_ADDITIVE, SMOKE_FOG_SCREEN_DIRECT,
    SMOKE_WORLD_LIGHTING, SMOKE_WORLD_LIGHTING_DECAL };

static BOOL draw_opaque_pair(HaloMetalBspOpaque *material, id<MTLRenderCommandEncoder> render,
    id<MTLBuffer> vertices, id<MTLBuffer> indices, id<MTLTexture> base, id<MTLTexture> light,
    id<MTLTexture> detail, id<MTLTexture> secondary, id<MTLTexture> micro, id<MTLTexture> bump,
    const float *params, id<MTLTexture> emission, const struct metal_bsp_emission *emit, const float clip[16])
{
    return [material drawOpaque:render stage:METAL_BSP_BAKED_ILLUMINATION rejectStencil:NO bakedDepth:nil
        vertices:vertices indices:indices firstIndex:0 indexCount:3 baseTexture:nil lightmap:light
        detail:nil secondary:nil micro:nil bump:bump materialParams:params
        emission:emission emissionParams:emit clipFromWorld:clip viewportScale:NULL] &&
        [material drawOpaque:render stage:METAL_BSP_ALBEDO rejectStencil:NO bakedDepth:nil
        vertices:vertices indices:indices firstIndex:0 indexCount:3 baseTexture:base lightmap:nil
        detail:detail secondary:secondary micro:micro bump:nil materialParams:params
        emission:nil emissionParams:NULL clipFromWorld:clip viewportScale:NULL];
}

static BOOL draw_opaque_variant(id<MTLDevice> device, HaloMetalBspOpaque *material,
    id<MTLRenderCommandEncoder> render, id<MTLBuffer> vertices, id<MTLBuffer> indices,
    id<MTLTexture> base, id<MTLTexture> light, const float clip[16], enum smoke_pass effect)
{
    id<MTLTexture> primary = material_texture(device, (const unsigned char[]){64,128,192,0, 64,128,192,0});
    id<MTLTexture> micro = material_texture(device, (const unsigned char[]){128,160,128,128, 128,160,128,128});
    const float params[16] = {
        1,1,1,1, 1,1,0.5f,0, 1,1,1,9, 1,1,2,effect == SMOKE_CUTOUT ? 2 : 1,
    };
    id<MTLTexture> emission = effect == SMOKE_EMISSION ?
        material_texture(device, (const unsigned char[]){255,0,0,0, 255,0,0,0}) : nil;
    const struct metal_bsp_emission emit = {.primary = {0.5f,0,0}, .controls = {emission != nil,1}};
    return draw_opaque_pair(material, render, vertices, indices, base, light, primary, base,
        micro, effect == SMOKE_CUTOUT ? primary : base, params, emission, &emit, clip);
}

static BOOL draw_specular(id<MTLDevice> device, HaloMetalBspOpaque *material,
    id<MTLRenderCommandEncoder> render, id<MTLBuffer> vertices, id<MTLBuffer> indices,
    id<MTLTexture> light, float clip[16], enum metal_bsp_light_mode mode, BOOL maskAlpha)
{
    const unsigned char flat[] = {128,128,255,255, 128,128,255,255};
    id<MTLTexture> bump = material_texture(device, flat);
    id<MTLTexture> normalization = solid_cube(device, (const unsigned char[]){127,127,255,255});
    id<MTLTexture> black = material_texture(device, (const unsigned char[8]){0});
    const struct metal_bsp_reflection mask = {.parallel = {0,0,0,0.5f}};
    id<MTLTexture> attenuation = nil;
    id<MTLSamplerState> sampler = nil;
    if (mode == METAL_BSP_LIGHT_POINT || mode == METAL_BSP_LIGHT_DIFFUSE) {
        MTLTextureDescriptor *volume = [MTLTextureDescriptor new];
        volume.textureType = MTLTextureType3D;
        volume.pixelFormat = MTLPixelFormatRGBA8Unorm;
        volume.storageMode = MTLStorageModeShared;
        volume.usage = MTLTextureUsageShaderRead;
        attenuation = [device newTextureWithDescriptor:volume];
        if (!attenuation) return NO;
        const unsigned char contribution = maskAlpha ? 64 : 96;
        const unsigned char falloff[] = {contribution,contribution,contribution,255};
        [attenuation replaceRegion:MTLRegionMake3D(0,0,0,1,1,1) mipmapLevel:0 slice:0
            withBytes:falloff bytesPerRow:4 bytesPerImage:4];
        if (mode == METAL_BSP_LIGHT_POINT)
            light = attenuation;
        else
            sampler = [device newSamplerStateWithDescriptor:[MTLSamplerDescriptor new]];
    }
    if (mode == METAL_BSP_LIGHT_SPOT)
        light = solid_cube(device, (const unsigned char[]){64,0,0,255});
    if (mode == METAL_BSP_LIGHT_DIFFUSE)
        light = solid_cube(device, (const unsigned char[]){255,255,255,255});
    const struct metal_bsp_specular specular = {
        .eye = {0,0,1,mode == METAL_BSP_LIGHT_POINT ? 0.5f : 1},
        .perpendicular = {1,0,0}, .parallel = {mode == METAL_BSP_LIGHT_DIFFUSE,0,0},
        .uv = {1,1}, .mode = mode, .light = {0,0,1,0.00001f},
        .gel = {{1,0,0}, {0,1,0}, {0,0,1}, {0,0,0,0.5f}},
    };
    const float viewport[4] = {0};
    clip[14] = 0.25f;
    if (maskAlpha && ![material drawReflection:render vertices:vertices indices:indices firstIndex:0 indexCount:3
        lightmap:black bump:nil normalization:nil reflection:nil parameters:&mask
        clipFromWorld:clip viewportScale:viewport])
        return NO;
    /* The nearer draw must not add a second highlight or disturb destination alpha. */
    const float depths[] = {0.125f, 0.25f};
    for (unsigned i = 0; i < 2; ++i) {
        clip[14] = depths[i];
        if (![material drawSpecular:render vertices:vertices indices:indices firstIndex:0 indexCount:3
            bump:bump lightmap:light normalization:normalization attenuation:attenuation attenuationSampler:sampler
            parameters:&specular
            clipFromWorld:clip viewportScale:viewport])
            return NO;
    }
    return YES;
}

static BOOL draw_water(id<MTLDevice> device, HaloMetalBspOpaque *material,
    id<MTLRenderCommandEncoder> render, id<MTLBuffer> vertices, id<MTLBuffer> indices,
    const float clip[16])
{
    id<MTLTexture> base = material_texture(device, (const unsigned char[]){128,128,128,128, 128,128,128,128});
    id<MTLTexture> ripple = material_texture(device, (const unsigned char[]){128,128,255,255, 128,128,255,255});
    id<MTLTexture> normal = solid_cube(device, (const unsigned char[]){128,128,255,255});
    id<MTLTexture> reflected = solid_cube(device, (const unsigned char[]){128,0,0,255});
    const struct metal_bsp_water params = {
        .eye = {0,0,1}, .tint = {1,1,1}, .opacity = {0.5f,0.5f},
        .alpha_mask = 1, .background = 1,
    };
    const float viewport[4] = {0};
    return [material drawWater:render vertices:vertices indices:indices firstIndex:0 indexCount:3
        base:base ripple:ripple normal:normal reflection:reflected parameters:&params
        clipFromWorld:clip viewportScale:viewport];
}

static BOOL draw_additive(id<MTLDevice> device, HaloMetalBspOpaque *material,
    id<MTLRenderCommandEncoder> render, id<MTLBuffer> vertices, id<MTLBuffer> indices,
    const float clip[16], enum smoke_pass effect)
{
    id<MTLTexture> a = material_texture(device, (const unsigned char[]){128,0,0,128, 128,0,0,128});
    id<MTLTexture> d = material_texture(device, (const unsigned char[]){48,0,32,0, 48,0,32,0});
    id<MTLSamplerState> sampler = [device newSamplerStateWithDescriptor:[MTLSamplerDescriptor new]];
    id<MTLTexture> maps[] = {a, a, a, d};
    id<MTLSamplerState> samplers[] = {sampler, sampler, sampler, sampler};
    const struct metal_bsp_additive params = {
        .weight = {0,0,0,0.5f}, .shield = {effect == SMOKE_SHIELD,0,1,0},
        .blend = effect == SMOKE_ALPHA_BLEND ? METAL_BSP_BLEND_ALPHA : METAL_BSP_BLEND_ADD,
    };
    const float viewport[4] = {0};
    return [material drawAdditive:render vertices:vertices indices:indices firstIndex:0 indexCount:3
        maps:maps samplers:samplers parameters:&params clipFromWorld:clip viewportScale:viewport];
}

static BOOL draw_shadow(id<MTLDevice> device, HaloMetalBspOpaque *material,
    id<MTLRenderCommandEncoder> render, id<MTLBuffer> vertices, id<MTLBuffer> indices, float clip[16])
{
    id<MTLTexture> map = material_texture(device, (const unsigned char[]){128,0,0,255, 128,0,0,255});
    id<MTLTexture> fade = material_texture(device, (const unsigned char[]){0,0,0,255, 0,0,0,255});
    if (!map || !fade) return NO;
    const struct metal_bsp_shadow params = {
        .projection = {{0,0,0,0.5f}, {0,0,0,0.5f}, {0}, {0}, {0,0,-1,0}},
    };
    const float viewport[4] = {0}, depths[] = {0.125f, 0.25f};
    for (unsigned i = 0; i < 2; ++i) {
        clip[14] = depths[i];
        if (![material drawShadow:render vertices:vertices indices:indices firstIndex:0 indexCount:3
            shadowMap:map cornerFade:fade rejectStencil:YES parameters:&params clipFromWorld:clip
            viewportScale:viewport]) return NO;
    }
    return YES;
}

static BOOL draw_reflection(id<MTLDevice> device, HaloMetalBspOpaque *material,
    id<MTLRenderCommandEncoder> render, id<MTLBuffer> vertices, id<MTLBuffer> indices,
    const float clip[16], BOOL mirror)
{
    id<MTLTexture> light = material_texture(device, (const unsigned char[]){128,0,0,255, 128,0,0,255});
    id<MTLTexture> normal = solid_cube(device, (const unsigned char[]){128,128,255,255});
    id<MTLTexture> source = mirror ?
        material_texture(device, (const unsigned char[]){0,0,0,255, 0,0,128,255}) :
        solid_cube(device, (const unsigned char[]){0,0,64,255});
    if (!light || !normal || !source) return NO;
    const struct metal_bsp_reflection mask = {.parallel = {0,0,0,0.5f}};
    const struct metal_bsp_reflection reflection = {
        .eye = {0,0,1}, .facing = {0,0,1}, .perpendicular = {1,1,1,1},
        .parallel = {1,1,1,1}, .mode = mirror ? METAL_BSP_REFLECTION_PLANAR : METAL_BSP_REFLECTION_FLAT,
    };
    const float viewport[4] = {0};
    return [material drawReflection:render vertices:vertices indices:indices firstIndex:0 indexCount:3
        lightmap:light bump:nil normalization:nil reflection:nil parameters:&mask clipFromWorld:clip viewportScale:viewport] &&
        [material drawReflection:render vertices:vertices indices:indices firstIndex:0 indexCount:3
        lightmap:nil bump:light normalization:normal reflection:source parameters:&reflection clipFromWorld:clip viewportScale:viewport];
}

static BOOL render_and_check(id<MTLDevice> device, HaloMetalBspOpaque *material, enum smoke_pass effect)
{
    /* A synthetic normalized BSP material: vertex zero is unused and the
       selected surface is not the first in the BSP. All UVs are (0.25, 0.5).
       macOS is little-endian, like these float/packed-vector records. */
    static const struct {
        uint32_t environment[4][8];
        uint32_t lightmap[4][2];
    } payload = {
        .environment = {
            {0},
            {0xbf800000, 0xbf800000, 0, 0x7fc00000, 0, 0, 0x3e800000, 0x3f000000},
            {0x40400000, 0xbf800000, 0, 0x7fc00000, 0, 0, 0x3e800000, 0x3f000000},
            {0xbf800000, 0x40400000, 0, 0x7fc00000, 0, 0, 0x3e800000, 0x3f000000},
        },
        /* Lightmap u near 0.75 selects the other texel. */
        .lightmap = {{0,0}, {0,0x3fff5fff}, {0,0x3fff5fff}, {0,0x3fff5fff}},
    };
    static const uint16_t surfaces[2][3] = {{0,0,0}, {1,2,3}};
    const struct halo_bsp_mesh_source source = {
        .vertex_data = &payload, .vertex_bytes = sizeof(payload), .vertex_count = 4, .lightmap_vertex_count = 4,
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
    description.pixelFormat = MTLPixelFormatDepth32Float_Stencil8;
    id<MTLTexture> depth = [device newTextureWithDescriptor:description];
    id<MTLTexture> base = material_texture(device, (const unsigned char[]){128,128,192,255, 255,0,255,255});
    id<MTLTexture> light = material_texture(device, (const unsigned char[]){0,255,0,255, 128,255,255,255});
    id<MTLBuffer> readback = [device newBufferWithLength:row_bytes * height
        options:MTLResourceStorageModeShared];
    id<MTLCommandQueue> queue = [device newCommandQueue];
    id<MTLCommandBuffer> command = [queue commandBuffer];
    if (!vertex_buffer || !index_buffer || !texture || !depth || !base || !light || !readback || !command) {
        fprintf(stderr, "Metal resource allocation failed\n");
        return NO;
    }
    MTLRenderPassDescriptor *pass = [MTLRenderPassDescriptor renderPassDescriptor];
    pass.colorAttachments[0].texture = texture;
    pass.colorAttachments[0].loadAction = MTLLoadActionClear;
    pass.colorAttachments[0].storeAction = MTLStoreActionStore;
    pass.depthAttachment.texture = depth;
    pass.depthAttachment.loadAction = MTLLoadActionClear;
    pass.depthAttachment.clearDepth = 1.0;
    pass.stencilAttachment.texture = depth;
    pass.stencilAttachment.loadAction = MTLLoadActionClear;
    pass.stencilAttachment.clearStencil = effect == SMOKE_STENCIL_REJECT ? 1 :
        effect == SMOKE_WORLD_LIGHTING ? 0 : 2;
    id<MTLRenderCommandEncoder> render = [command renderCommandEncoderWithDescriptor:pass];
    if (!render) return NO;
    float clip[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0.25f,1};
    BOOL drawn;
    if (effect == SMOKE_WORLD_LIGHTING || effect == SMOKE_WORLD_LIGHTING_DECAL) {
        id<MTLTexture> baked = material_texture(device, (const unsigned char[]){255,255,255,255, 255,255,255,255});
        drawn = [material drawOpaque:render stage:METAL_BSP_BAKED_ILLUMINATION rejectStencil:NO bakedDepth:nil
            vertices:vertex_buffer indices:index_buffer firstIndex:0 indexCount:3 baseTexture:nil lightmap:baked
            detail:nil secondary:nil micro:nil bump:base materialParams:NULL
            emission:nil emissionParams:NULL clipFromWorld:clip viewportScale:NULL];
        drawn = drawn && draw_shadow(device, material, render, vertex_buffer, index_buffer, clip);
        for (unsigned i = 0; i < 2; ++i)
            drawn = drawn && draw_specular(device, material, render, vertex_buffer, index_buffer,
                light, clip, METAL_BSP_LIGHT_DIFFUSE, NO);
        drawn = drawn && [material drawOpaque:render stage:METAL_BSP_ALBEDO rejectStencil:YES bakedDepth:nil
            vertices:vertex_buffer indices:index_buffer firstIndex:0 indexCount:3 baseTexture:base lightmap:nil
            detail:base secondary:base micro:base bump:nil materialParams:NULL
            emission:nil emissionParams:NULL clipFromWorld:clip viewportScale:NULL];
    } else {
        drawn = effect == SMOKE_OPAQUE_VARIANT || effect == SMOKE_CUTOUT || effect == SMOKE_EMISSION ?
            draw_opaque_variant(device, material, render, vertex_buffer, index_buffer, base, light, clip, effect) :
            draw_opaque_pair(material, render, vertex_buffer, index_buffer, base, light,
                base, base, base, base, NULL, nil, NULL, clip);
        /* A different color behind the first draw must fail the depth test. */
        clip[14] = 0.75f;
        drawn = drawn && draw_opaque_pair(material, render, vertex_buffer, index_buffer, light, base,
            light, light, light, light, NULL, nil, NULL, clip);
    }
    if (effect == SMOKE_FOG) {
        const struct metal_bsp_fog fog = {
            .atmosphere = {1, 0, 0, 0}, .planar = {0, 0, 1, 0}, .density = {0.5f, 0, 0.25f, 0},
        };
        const float viewport[4] = {0};
        /* Even a nearer triangle must not fog the surface unless depth matches. */
        const float depths[] = {0.125f, 0.25f};
        for (unsigned i = 0; i < 2; ++i) {
            clip[14] = depths[i];
            drawn = drawn && [material drawFog:render vertices:vertex_buffer indices:index_buffer
                firstIndex:0 indexCount:3 atmospheric:base planar:light parameters:&fog
                clipFromWorld:clip viewportScale:viewport];
        }
    }
    if (effect >= SMOKE_FOG_SCREEN_TRANSMITTANCE && effect <= SMOKE_FOG_SCREEN_DIRECT) {
        const enum metal_bsp_fog_screen_composite composite = effect - SMOKE_FOG_SCREEN_TRANSMITTANCE;
        const float viewport[4] = {0};
        const float mask_uv[4] = {0,0,0,0.25f}, rejected_uv[4] = {0,0,0,0.75f};
        if (composite != METAL_BSP_FOG_SCREEN_DIRECT) {
            /* One-fifth on the blue ramp gives 0.4 density, stored as 0.6 visibility. */
            id<MTLTexture> density = material_texture(device, (const unsigned char[]){0,0,51,0, 0,0,255,0});
            clip[14] = 0.25f;
            drawn = drawn && [material drawFogScreenMask:render vertices:vertex_buffer indices:index_buffer
                firstIndex:0 indexCount:3 density:density plane:mask_uv nearRatio:0.25f equalDepth:YES
                writeDepth:composite == METAL_BSP_FOG_SCREEN_TRANSMITTANCE clipFromWorld:clip viewportScale:viewport];
            /* A nearer but nonmatching surface would overwrite alpha with 0. */
            clip[14] = 0.125f;
            drawn = drawn && [material drawFogScreenMask:render vertices:vertex_buffer indices:index_buffer
                firstIndex:0 indexCount:3 density:density plane:rejected_uv nearRatio:0.25f equalDepth:YES
                writeDepth:NO clipFromWorld:clip viewportScale:viewport];
        }
        id<MTLTexture> layers = material_texture(device, (const unsigned char[]){255,0,0,0, 128,0,0,0});
        id<MTLTexture> maps[METAL_BSP_FOG_SCREEN_LAYERS] = {layers,layers};
        const struct metal_bsp_fog_screen screen = {
            /* Distinct animated offsets, with the second texture coordinate wrapping. */
            .uv = {{{0,0,0,0.25f}}, {{0,0,0,1.75f}}},
            .weights = {{0.5f,0,0}, {0.5f,0,0}}, .tint = {1,0,0},
        };
        drawn = drawn && [material drawFogScreen:render textures:maps layerCount:2 parameters:&screen
            composite:composite viewportScale:viewport];
    }
    if (effect == SMOKE_REFLECTION || effect == SMOKE_MIRROR) {
        clip[14] = 0.25f;
        drawn = drawn && draw_reflection(device, material, render, vertex_buffer, index_buffer,
            clip, effect == SMOKE_MIRROR);
    }
    if (effect == SMOKE_SHADOW || effect == SMOKE_STENCIL_REJECT)
        drawn = drawn && draw_shadow(device, material, render, vertex_buffer, index_buffer, clip);
    if (effect == SMOKE_ADDITIVE || effect == SMOKE_SHIELD || effect == SMOKE_ALPHA_BLEND) {
        clip[14] = 0.25f;
        drawn = drawn && draw_additive(device, material, render, vertex_buffer, index_buffer,
            clip, effect);
    }
    if (effect == SMOKE_WATER) {
        clip[14] = 0.25f;
        drawn = drawn && draw_water(device, material, render, vertex_buffer, index_buffer, clip);
    }
    if (effect == SMOKE_SPECULAR || effect == SMOKE_POINT_SPECULAR ||
        effect == SMOKE_SPOT || effect == SMOKE_DIFFUSE) {
        const enum metal_bsp_light_mode mode = effect == SMOKE_POINT_SPECULAR ? METAL_BSP_LIGHT_POINT :
            effect == SMOKE_SPOT ? METAL_BSP_LIGHT_SPOT :
            effect == SMOKE_DIFFUSE ? METAL_BSP_LIGHT_DIFFUSE : METAL_BSP_LIGHT_BAKED;
        drawn = drawn && draw_specular(device, material, render, vertex_buffer, index_buffer, light, clip, mode, YES);
    }
    [render endEncoding];
    if (!drawn) return NO;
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
    /* Fog combines 50% atmosphere and 25% planar, leaving 37.5% of the background. */
    /* A red lightmap of 128 gives alpha 160; 40 of the cube's 64 blue levels are added. */
    /* The mirror projects U=0.53125, sampling blue=72 instead of the mesh UV's blue=0. */
    /* Only matching depth and clear stencil bit zero permit the 50% red and alpha blend. */
    const int expected[][4] = {
        {192,128,64,255}, {136,48,120,255}, {232,128,64,160},
        {237,128,64,160}, {192,128,32,127}, {192,128,64,255},
        {192,128,128,255}, {208,128,88,255},
        /* Half background RGB plus the red reflection at quarter opacity. */
        {96,64,64,64},
        /* Summed lightmap RGB saturates; the half-strength highlight is masked by 0.5 alpha. */
        {192,128,128,128},
        /* The quarter-strength attenuation volume leaves 32 red levels after blending. */
        {192,128,96,128},
        /* Animated magenta base, primary multiply and micro biased-add. Mask ignores primary alpha. */
        {193,65,33,128},
        /* The spotlight's half-faded red gel still blends through the destination mask. */
        {192,128,96,128},
        /* Diffuse adds 64 red levels independently of destination alpha. */
        {192,128,128,128},
        /* A cutout writes neither color nor depth; the farther draw shows through. */
        {0,0,0,255},
        /* Red emission raises the red lighting term to one before albedo. */
        {193,65,65,128},
        /* Half visibility × half texture alpha = quarter-strength alpha blend. */
        {144,96,80,255},
        /* Two layers leave ~0.375 transmission over the unmasked 40%. */
        {192,128,64,191},
        /* Add ~0.625 fog to that same 40%, leaving the mask untouched. */
        {192,128,128,153},
        /* No mask: ~37.5% of the original RGB remains, with red fog over it. */
        {72,48,183,255},
        /* Red 127 after shadow + two 96 contributions saturates before half-red albedo. */
        {192,128,128,127},
        /* Alpha-tested decal's stencil bit prevents the albedo multiply, not the light draws. */
        {255,255,255,127},
    };
    const int *bgra = expected[effect];
    if (abs(pixel[0] - bgra[0]) > 1 || abs(pixel[1] - bgra[1]) > 1 ||
        abs(pixel[2] - bgra[2]) > 1 || abs(pixel[3] - bgra[3]) > 1) {
        fprintf(stderr, "Metal readback did not match effect %d: BGRA=%u,%u,%u,%u\n",
            effect, pixel[0], pixel[1], pixel[2], pixel[3]);
        return NO;
    }
    return YES;
}

struct lighting_trace {
    enum metal_world_lighting_pass passes[16];
    unsigned count;
};

static void record_lighting_pass(void *scene, enum metal_world_lighting_pass pass)
{
    struct lighting_trace *trace = scene;
    if (trace->count < sizeof(trace->passes) / sizeof(trace->passes[0]))
        trace->passes[trace->count] = pass;
    ++trace->count;
}

static bool check_lighting_schedule(void)
{
    const enum metal_world_lighting_pass full[] = { METAL_WORLD_BAKED, METAL_WORLD_FLARE_OCCLUSION,
        METAL_WORLD_SHADOW_RECEIVERS, METAL_WORLD_DYNAMIC_DIFFUSE, METAL_WORLD_LIGHT_DECALS,
        METAL_WORLD_CUTOUT_DECALS, METAL_WORLD_ALBEDO };
    const enum metal_world_lighting_pass without_decals[] = { METAL_WORLD_BAKED, METAL_WORLD_FLARE_OCCLUSION,
        METAL_WORLD_SHADOW_RECEIVERS, METAL_WORLD_DYNAMIC_DIFFUSE, METAL_WORLD_ALBEDO };
    struct lighting_trace trace = {0};
    struct metal_world_lighting_inputs inputs = {
        .color = 1, .depth_stencil = 2, .logical_size = {640,480},
        .clip = {{1,0,0,0}, {0,1,0,0}, {0,0,1,0}, {0,0,0,1}},
    };
    struct metal_world_lighting_view view = {
        .inputs = &inputs, .decals = true, .submit = record_lighting_pass, .scene = &trace,
    };
    if (!metal_world_render_opaque_lighting(&view) || trace.count != sizeof(full) / sizeof(full[0]) ||
        memcmp(trace.passes, full, sizeof(full)))
        return false;
    trace.count = 0;
    view.decals = false;
    if (!metal_world_render_opaque_lighting(&view) ||
        trace.count != sizeof(without_decals) / sizeof(without_decals[0]) ||
        memcmp(trace.passes, without_decals, sizeof(without_decals)))
        return false;
    trace.count = 0;
    const enum metal_world_lighting_pass extended[] = { METAL_WORLD_BAKED, METAL_WORLD_FLARE_OCCLUSION,
        METAL_WORLD_SHADOW_RECEIVERS, METAL_WORLD_DYNAMIC_DIFFUSE, METAL_WORLD_LIGHT_DECALS,
        METAL_WORLD_CUTOUT_DECALS, METAL_WORLD_ALBEDO, METAL_WORLD_PRIMARY_DECALS, METAL_WORLD_SECONDARY_DECALS,
        METAL_WORLD_DYNAMIC_SPECULAR, METAL_WORLD_BAKED_SPECULAR, METAL_WORLD_REFLECTION_MASK,
        METAL_WORLD_PLANAR_MIRROR, METAL_WORLD_REFLECTION, METAL_WORLD_QUEUE_TRANSPARENT, METAL_WORLD_FOG };
    view.decals = view.finish_world = view.specular = view.reflections = true;
    if (!metal_world_render_opaque_lighting(&view) || trace.count != sizeof(extended) / sizeof(extended[0]) ||
        memcmp(trace.passes, extended, sizeof(extended)))
        return false;
    trace.count = 0;
    inputs.depth_stencil = inputs.color;
    if (metal_world_render_opaque_lighting(&view) || trace.count != 0)
        return false;
    inputs.depth_stencil = 2;
    inputs.logical_size[1] = 0;
    if (metal_world_render_opaque_lighting(&view) || trace.count != 0)
        return false;
    inputs.logical_size[1] = 480;
    view.submit = NULL;
    return !metal_world_render_opaque_lighting(NULL) &&
        !metal_world_render_opaque_lighting(&view) && trace.count == 0;
}

/* Model consecutive BSP lifetimes on the GPU: old resource owners go away
 * and new ones allocate before any of the queued copies can run. */
static bool check_in_flight_retirement(id<MTLDevice> device)
{
    enum { cycles = 4, stride = 256 };
    id<MTLSharedEvent> gate = [device newSharedEvent];
    id<MTLCommandQueue> queue = [device newCommandQueue];
    id<MTLBuffer> result = [device newBufferWithLength:cycles * stride options:MTLResourceStorageModeShared];
    if (!gate || !queue || !result) return false;
    id<MTLCommandBuffer> submitted[cycles] = {nil};
    for (unsigned i = 0; i < cycles; ++i) {
        @autoreleasepool {
            const uint8_t value = (uint8_t)(17 + i * 37);
            id<MTLTexture> texture = material_texture(device, (const unsigned char[8]){value,0,0,255,0,0,0,255});
            id<MTLCommandBuffer> commands = [queue commandBuffer];
            if (!texture || !commands) break;
            [commands encodeWaitForEvent:gate value:1];
            id<MTLBlitCommandEncoder> blit = [commands blitCommandEncoder];
            if (!blit) break;
            [blit copyFromTexture:texture sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0,0,0)
                sourceSize:MTLSizeMake(1,1,1) toBuffer:result destinationOffset:i * stride
                destinationBytesPerRow:stride destinationBytesPerImage:stride];
            [blit endEncoding];
            submitted[i] = commands;
            [commands commit];
        }
    }
    gate.signaledValue = 1;
    const uint8_t *bytes = result.contents;
    bool ok = bytes != NULL;
    for (unsigned i = 0; i < cycles; ++i) {
        [submitted[i] waitUntilCompleted];
        ok = ok && submitted[i].status == MTLCommandBufferStatusCompleted && bytes[i * stride] == 17 + i * 37;
    }
    return ok;
}

int main(void)
{
    if (!check_lighting_schedule()) {
        fprintf(stderr, "Native opaque lighting schedule did not preserve pass order\n");
        return 1;
    }
    @autoreleasepool {
        id<MTLDevice> device = MTLCreateSystemDefaultDevice();
        if (!device) {
            fprintf(stderr, "No Metal device available\n");
            return 1;
        }
        if (!check_in_flight_retirement(device)) {
            fprintf(stderr, "BSP texture retirement readback did not match\n");
            return 1;
        }
        NSError *error = nil;
        HaloMetalBspOpaque *material = [[HaloMetalBspOpaque alloc] initWithDevice:device
            colorFormat:MTLPixelFormatBGRA8Unorm depthFormat:MTLPixelFormatDepth32Float_Stencil8 sampleCount:1 reversedDepth:NO error:&error];
        if (!material) {
            fprintf(stderr, "Native BSP material pipeline creation failed: %s\n",
                error ? error.description.UTF8String : "invalid configuration");
            return 1;
        }
        if (!render_and_check(device, material, SMOKE_OPAQUE) ||
            !render_and_check(device, material, SMOKE_FOG) ||
            !render_and_check(device, material, SMOKE_REFLECTION) ||
            !render_and_check(device, material, SMOKE_MIRROR) ||
            !render_and_check(device, material, SMOKE_SHADOW) ||
            !render_and_check(device, material, SMOKE_STENCIL_REJECT) ||
            !render_and_check(device, material, SMOKE_ADDITIVE) ||
            !render_and_check(device, material, SMOKE_SHIELD) ||
            !render_and_check(device, material, SMOKE_WATER) ||
            !render_and_check(device, material, SMOKE_SPECULAR) ||
            !render_and_check(device, material, SMOKE_POINT_SPECULAR) ||
            !render_and_check(device, material, SMOKE_OPAQUE_VARIANT) ||
            !render_and_check(device, material, SMOKE_SPOT) ||
            !render_and_check(device, material, SMOKE_DIFFUSE) ||
            !render_and_check(device, material, SMOKE_CUTOUT) ||
            !render_and_check(device, material, SMOKE_EMISSION) ||
            !render_and_check(device, material, SMOKE_ALPHA_BLEND) ||
            !render_and_check(device, material, SMOKE_FOG_SCREEN_TRANSMITTANCE) ||
            !render_and_check(device, material, SMOKE_FOG_SCREEN_ADDITIVE) ||
            !render_and_check(device, material, SMOKE_FOG_SCREEN_DIRECT) ||
            !render_and_check(device, material, SMOKE_WORLD_LIGHTING) ||
            !render_and_check(device, material, SMOKE_WORLD_LIGHTING_DECAL)) return 1;
        printf("Metal smoke test passed on %s (world schedule, BSP materials, stencil, depth, GPU readback)\n",
            device.name.UTF8String);
        return 0;
    }
}
