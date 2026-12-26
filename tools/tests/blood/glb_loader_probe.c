/* Admit a Blood-produced GLB through the existing C GLB scene/image loader. */
#include "../../../engine/platform/glb.h"
#include "../../../games/halo/assets/media/bitmap_catalog.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
    FILE *file = argc == 2 ? fopen(argv[1], "rb") : NULL;
    if (!file) return 2;
    if (fseek(file, 0, SEEK_END) != 0) { fclose(file); return 2; }
    int32_t length = ftell(file);
    if (length <= 0 || fseek(file, 0, SEEK_SET) != 0) { fclose(file); return 2; }
    unsigned char *data = malloc((size_t)length);
    if (!data || fread(data, 1, (size_t)length, file) != (size_t)length) {
        free(data); fclose(file); return 2;
    }
    fclose(file);
    struct chupa_scene3 scene = {0};
    struct chupa_glb_motion motion = {0};
    const char *error = chupa_glb_memory_images(data, (size_t)length, &scene, &motion,
                                                 halo_texture_ktx2);
    int status = 0;
    if (error) {
        fprintf(stderr, "%s\n", error);
        status = 1;
    } else {
        printf("instances=%zu primitives=%zu vertices=%zu indices=%zu textures=%zu joints=%u\n",
               scene.instance_count, scene.primitive_count, scene.mesh.count,
               scene.index_count, scene.texture_count, (unsigned)motion.joint_count);
        if (!scene.instance_count || !scene.primitive_count || !scene.index_count ||
            scene.texture_count < 2) status = 1;
        /* The Blood 0-decode-address path decodes embedded KTX2 itself. */
        struct chupa_scene3 native = {0};
        struct chupa_glb_motion native_motion = {0};
        const char *native_error = chupa_glb_memory_images(data, (size_t)length,
            &native, &native_motion, NULL);
        if (native_error) {
            fprintf(stderr, "internal KTX2 path: %s\n", native_error);
            status = 1;
        } else if (native.texture_count != scene.texture_count ||
                   native.instance_count != scene.instance_count ||
                   native_motion.joint_count != motion.joint_count) {
            fprintf(stderr, "internal KTX2 path changed scene shape\n");
            status = 1;
        } else {
            for (size_t i = 0; i < scene.texture_count; i++) {
                const struct chupa_texture3 *a = &scene.textures[i], *b = &native.textures[i];
                size_t bytes = 0;
                uint32_t w = a->width, h = a->height;
                if (a->width != b->width || a->height != b->height ||
                    a->levels != b->levels || !a->rgba || !b->rgba) {
                    status = 1;
                    break;
                }
                for (uint32_t level = 0; level < a->levels; level++) {
                    bytes += (size_t)w * h * 4;
                    if (w > 1) w /= 2;
                    if (h > 1) h /= 2;
                }
                if (memcmp(a->rgba, b->rgba, bytes) != 0) {
                    fprintf(stderr, "internal KTX2 pixels differ at texture %zu\n", i);
                    status = 1;
                    break;
                }
            }
        }
        chupa_glb_motion_free(&native_motion);
        chupa_glb_free(&native);
    }
    chupa_glb_motion_free(&motion);
    chupa_glb_free(&scene);
    free(data);
    return status;
}
