static id<MTLRenderPipelineState> edr_present_pipeline;
/* One snapshot for the whole frame. With no display headroom, use the
   ordinary SDR tone curve and sRGB decoding in the float drawable. */
static struct {
    float peak_in_paper_whites;
    float ui_over_paper;
    float ui_in_display_whites;
    float peak_in_display_whites;
} hdr_display = {1.0f, 1.0f, 1.0f, 1.0f};

void macos_metal_hdr_display(float headroom, int32_t paper_nits, int32_t peak_nits, int32_t ui_nits)
{
    if (!isfinite(headroom) || headroom <= 1.0f) {
        hdr_display.peak_in_paper_whites = hdr_display.ui_over_paper = 1.0f;
        hdr_display.ui_in_display_whites = hdr_display.peak_in_display_whites = 1.0f;
        return;
    }
    /* EDR specifies a ratio, not absolute luminance. Use upstream's macOS
       100-nit convention for user-entered brightness settings. */
    const float desktop_white_nits = 100.0f;
    const float requested_peak = peak_nits > 0 ?
        fminf(10000.0f, fmaxf(400.0f, (float)peak_nits)) / desktop_white_nits : headroom;
    const float peak = fminf(headroom, requested_peak);
    const float paper = fminf(peak, paper_nits > 0 ?
        fminf(500.0f, fmaxf(80.0f, (float)paper_nits)) / desktop_white_nits : 1.0f);
    const float ui = fminf(peak, ui_nits > 0 ?
        fminf(500.0f, fmaxf(80.0f, (float)ui_nits)) / desktop_white_nits : paper);
    hdr_display.peak_in_paper_whites = peak / paper;
    hdr_display.ui_over_paper = ui / paper;
    hdr_display.ui_in_display_whites = ui;
    hdr_display.peak_in_display_whites = peak;
}

void macos_metal_hdr_enable_output(void)
{
#if TARGET_OS_OSX
    @autoreleasepool {
        NSError *error = nil;
        id<MTLLibrary> library = [device newLibraryWithSource:utility_source options:nil error:&error];
        if (!library)
            host_fatal("Metal: cannot compile EDR present shader: %s", error.localizedDescription.UTF8String);
        MTLRenderPipelineDescriptor *descriptor = [MTLRenderPipelineDescriptor new];
        descriptor.vertexFunction = present_vertex;
        descriptor.fragmentFunction = [library newFunctionWithName:@"edr_present_fragment"];
        descriptor.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA16Float;
        edr_present_pipeline = [device newRenderPipelineStateWithDescriptor:descriptor error:&error];
        if (!edr_present_pipeline)
            host_fatal("Metal: cannot create EDR present pipeline: %s", error.localizedDescription.UTF8String);
        CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceExtendedLinearSRGB);
        if (!space)
            host_fatal("Metal: cannot create the extended linear sRGB color space");
        layer.colorspace = space;
        CGColorSpaceRelease(space);
        layer.pixelFormat = MTLPixelFormatRGBA16Float;
        layer.wantsExtendedDynamicRangeContent = YES;
        platform_log("Metal: EDR output enabled (extended linear sRGB)");
    }
#endif
}

/* The curves match xgpu_tone_map.h. Input and output are gamma 2.2;
   rescale the scene so encoded 1.0 is the UI white for later UI blending. */
static NSString *const tone_source =
    @"#include <metal_stdlib>\n"
    "using namespace metal;\n"
    "vertex float4 tone_vertex(uint id [[vertex_id]]) {\n"
    "    return float4(id == 1 ? 3.0 : -1.0, id == 2 ? 3.0 : -1.0, 0.0, 1.0);\n"
    "}\n"
    "float extended_reinhard(float x, float white) { return x * (1.0 + x / (white * white)) / (1.0 + x); }\n"
    "fragment float4 tone_fragment(float4 pos [[position]], texture2d<float> scene [[texture(0)]],\n"
    "    constant float4 &settings [[buffer(0)]]) {\n"
    "    float3 c = pow(max(scene.read(uint2(pos.xy)).rgb, 0.0), float3(2.2)) * settings.y;\n"
    "    float peak = settings.z;\n"
    "    if (settings.x < 0.5) {\n"
    "        float largest = max(c.r, max(c.g, c.b));\n"
    "        float knee = min(0.8 * peak, 1.0);\n"
    "        if (largest > knee) {\n"
    "            float range = peak - knee;\n"
    "            float roll = extended_reinhard((largest - knee) / range, (8.0 * peak - knee) / range);\n"
    "            c *= (knee + range * roll) / largest;\n"
    "        }\n"
    "    } else if (settings.x < 1.5) {\n"
    "        float3 x = c / peak;\n"
    "        c = peak * (x * (2.51 * x + 0.03) / (x * (2.43 * x + 0.59) + 0.14));\n"
    "    } else {\n"
    "        float luma = dot(c, float3(0.2126, 0.7152, 0.0722)) / peak;\n"
    "        if (luma > 0.0) c *= extended_reinhard(luma, 8.0) / luma;\n"
    "    }\n"
    "    return float4(pow(clamp(c, 0.0, peak) / settings.w, float3(1.0 / 2.2)), 1.0);\n"
    "}\n";

static id<MTLRenderPipelineState> tone_pipeline(NSUInteger samples)
{
    static id<MTLLibrary> library;
    static id<MTLRenderPipelineState> pipelines[9]; /* 1, 2, 4, or 8 samples */
    assert(samples > 0 && samples < sizeof(pipelines) / sizeof(pipelines[0]));
    if (!pipelines[samples]) {
        NSError *error = nil;
        if (!library)
            library = [device newLibraryWithSource:tone_source options:nil error:&error];
        if (!library)
            host_fatal("Metal: cannot compile tone mapping: %s", error.localizedDescription.UTF8String);
        MTLRenderPipelineDescriptor *descriptor = [MTLRenderPipelineDescriptor new];
        descriptor.vertexFunction = [library newFunctionWithName:@"tone_vertex"];
        descriptor.fragmentFunction = [library newFunctionWithName:@"tone_fragment"];
        descriptor.rasterSampleCount = samples;
        descriptor.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA16Float;
        descriptor.colorAttachments[0].writeMask = MTLColorWriteMaskRed | MTLColorWriteMaskGreen | MTLColorWriteMaskBlue;
        pipelines[samples] = [device newRenderPipelineStateWithDescriptor:descriptor error:&error];
        if (!pipelines[samples])
            host_fatal("Metal: cannot create tone mapping pipeline: %s", error.localizedDescription.UTF8String);
    }
    return pipelines[samples];
}

void macos_metal_tone_map(gpu_texture handle, const int32_t corners[4], float curve, float exposure)
{
    @autoreleasepool {
        MetalTexture *record = texture_record(handle);
        id<MTLTexture> target = record ? record->texture : nil;
        if (target.pixelFormat != MTLPixelFormatRGBA16Float || corners[0] < 0 || corners[1] < 0 ||
            corners[2] <= corners[0] || corners[3] <= corners[1] ||
            (NSUInteger)corners[2] > target.width || (NSUInteger)corners[3] > target.height)
            return;

        command_buffer();
        pass_end(); /* Resolve color for the copy and preserve depth for the HUD. */
        if (!post_copy_color(target))
            host_fatal("Metal: cannot copy HDR scene for tone mapping");
        MTLRenderPassDescriptor *pass = [MTLRenderPassDescriptor renderPassDescriptor];
        /* Write back into the multisample attachment when present, so the next
           HUD pass cannot resolve over the tone-mapped result. Preserve alpha. */
        metal_msaa_color(pass.colorAttachments[0], target, record->multisample);
        pass.colorAttachments[0].loadAction = MTLLoadActionLoad;
        id<MTLRenderCommandEncoder> draw = [commands renderCommandEncoderWithDescriptor:pass];
        if (!draw)
            host_fatal("Metal: cannot encode tone mapping");
        draw.label = @"HDR scene tone mapping (RGB only)";
        float settings[4] = {curve, exposure, hdr_display.peak_in_paper_whites, hdr_display.ui_over_paper};
        [draw setRenderPipelineState:tone_pipeline(pass.colorAttachments[0].texture.sampleCount)];
        [draw setViewport:(MTLViewport){0, 0, (double)target.width, (double)target.height, 0, 1}];
        [draw setScissorRect:(MTLScissorRect){corners[0], corners[1],
            corners[2] - corners[0], corners[3] - corners[1]}];
        [draw setFragmentTexture:post_color atIndex:0];
        [draw setFragmentBytes:settings length:sizeof(settings) atIndex:0];
        [draw drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
        [draw endEncoding];
        use_texture(record);
    }
}
