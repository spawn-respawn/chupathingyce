"""Exercise the shared MCC registry with Metal's texture ownership contract."""
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

from metal_paths import ROOT

STUB = r'''
#include <assert.h>
#include <stdint.h>
#include <stddef.h>
typedef uint32_t DWORD, D3DCOLOR, gpu_texture;
typedef int BOOL;
#define TRUE 1
#define FALSE 0
#define GPU_TEXTURE_2D 1
#define GPU_TEXTURE_3D 2
#define GPU_TEXTURE_CUBE 3
#define D3DFMT_LIN_A8R8G8B8 0x12
#define D3DFMT_PORT_BC7 0x42
static BOOL native_bc7, reject_bc7;
static unsigned bc7_attempts;
static BOOL xgpu_mcc_native_bc7(void) { return native_bc7; }
#define D3DCOMMON_TYPE_TEXTURE 0x40000
struct xgpu_texture_description {
    unsigned long format, width, height, depth, levels, pitch;
    BOOL cube_map, linear, compressed, hires, hires_coverage, hires_point_threshold;
};
static void xgpu_texture_describe(DWORD f, DWORD s, struct xgpu_texture_description *d) {
    (void)s;
    *d = (struct xgpu_texture_description){.format=f, .width=4, .height=4, .depth=1, .levels=1};
}
static unsigned long xgpu_texture_face_size(const struct xgpu_texture_description *d) {
    return d->format == 0x0b ? 16 : 64;
}
static unsigned uploads, destroys, unbinds;
static gpu_texture xgpu_mcc_texture_upload(uint32_t type, const struct xgpu_texture_description *d,
    const void *pixels, unsigned long bytes, const D3DCOLOR *palette) {
    assert(type == GPU_TEXTURE_2D && d->width == 4 && pixels && bytes >= 16);
    if (d->format == 0x0b) assert(palette);
    if (d->format == D3DFMT_PORT_BC7) {
        assert(d->compressed && bytes == 16);
        bc7_attempts++;
        if (reject_bc7) return 0;
    }
    return ++uploads;
}
static void gpu_texture_destroy(gpu_texture handle) { assert(handle && handle <= uploads); destroys++; }
static void xgpu_mcc_texture_unbind(const DWORD *resource) { assert(resource[1] == UINT32_MAX); unbinds++; }
static void xgpu_mcc_texture_failed(const struct xgpu_texture_description *, const char *);
'''
HUD = r'''
static const struct { int mcc; } hud_hires_embedded[] = {{1}};
static const unsigned int hud_hires_embedded_count = 1;
static long hud_hires_mcc_asset(const void *bitmap) { (void)bitmap; return -1; }
static gpu_texture hud_hires_override_texture(long asset, unsigned long *levels) {
    (void)asset; (void)levels; return 0;
}
static int hud_hires_override_coverage(long asset) { (void)asset; return 0; }
static int hud_hires_override_point_threshold(long asset) { (void)asset; return 0; }
'''
MAIN = r'''
#include <stdarg.h>
int config_boolean(const char *key) { (void)key; return 0; }
void platform_log(const char *fmt, ...) { (void)fmt; }
int main(void) {
    int bitmap_a, bitmap_b, bitmap_pal;
    unsigned char a[64] = {1}, b[64] = {2}, pal[16] = {3};
    DWORD *first = mcc_texture_bridge_register(&bitmap_a, 6, 0, a, sizeof(a));
    DWORD *second = mcc_texture_bridge_register(&bitmap_b, 6, 0, b, sizeof(b));
    assert(first && second && first != second && !memcmp(first, second, 5 * sizeof(DWORD)));
    assert(!mcc_texture_bridge_register(&bitmap_pal, 6, 0, pal, sizeof(pal)));
    DWORD copy[5]; memcpy(copy, first, sizeof(copy));
    struct xgpu_texture_description d;
    gpu_texture handle;
    uint32_t type;
    assert(!xgpu_mcc_texture_get(copy, NULL, &handle, &type, &d));
    assert(uploads == 0);
    assert(xgpu_mcc_texture_get(first, NULL, &handle, &type, &d) && handle == 1);
    assert(xgpu_mcc_texture_get(second, NULL, &handle, &type, &d) && handle == 2);
    mcc_texture_bridge_meter(&bitmap_a);
    assert(xgpu_mcc_texture_get(first, NULL, &handle, &type, &d) && handle == 1);
    assert(uploads == 2 && d.hires_coverage && d.hires_point_threshold);
    DWORD *p = mcc_texture_bridge_register(&bitmap_pal, 0x0b, 0, pal, sizeof(pal));
    D3DCOLOR colors[256] = {1};
    assert(p && xgpu_mcc_texture_get(p, colors, &handle, &type, &d) && handle == 3);
    colors[1] = 2;
    assert(xgpu_mcc_texture_get(p, colors, &handle, &type, &d) && handle == 4 && destroys == 1);
    mcc_texture_bridge_dispose();
    assert(!mcc_texture_bridge_find(&bitmap_a) && !mcc_texture_bridge_find(&bitmap_b));
    assert(destroys == 4 && unbinds == 3);
    first = mcc_texture_bridge_register(&bitmap_a, 6, 0, b, sizeof(b));
    assert(first && xgpu_mcc_texture_get(first, NULL, &handle, &type, &d) && handle == 5);
    mcc_texture_bridge_dispose();
    assert(destroys == 5 && unbinds == 4);
    for (unsigned mode = 0; mode < 3; mode++) {
        native_bc7 = mode != 0;
        reject_bc7 = mode == 2;
        first = mcc_texture_bridge_register(&bitmap_a, 6, 0, a, sizeof(a));
        mcc_texture_bridge_set_bc7(&bitmap_a, pal, sizeof(pal));
        unsigned previous = uploads;
        assert(xgpu_mcc_texture_get(first, NULL, &handle, &type, &d));
        assert(handle == previous + 1 && d.format == 6);
        assert(bc7_attempts == mode);
        mcc_texture_bridge_dispose();
    }
    return 0;
}
'''


class MetalMCCBridgeTest(unittest.TestCase):
    def test_registered_textures_are_owned_by_the_map(self):
        cc = shutil.which("clang")
        if cc is None:
            self.skipTest("clang required")
        with tempfile.TemporaryDirectory(prefix="metal-mcc-") as tmp:
            folder = Path(tmp)
            shared = ROOT / "port/linux/src"
            (folder / "xgpu.h").write_text(STUB)
            (folder / "hud_hires.h").write_text(HUD)
            (folder / "platform.h").write_text("void platform_log(const char *, ...);\n")
            source = folder / "bridge.c"
            source.write_text((shared / "mcc_texture_bridge.c").read_text() + MAIN)
            binary = folder / "bridge"
            subprocess.run([cc, "-std=c11", "-Werror", "-DHALO_MCC=1", "-DHALO_MACOS_METAL_EXPERIMENTAL=1",
                            "-I", str(folder), "-I", str(shared), str(source), "-o", str(binary)],
                           check=True, timeout=30)
            subprocess.run([str(binary)], check=True, timeout=10)
