/* Admit a Blood-produced GLB through the existing C GLB scene/image loader. */
#include "../../../engine/platform/glb.h"
#include "../../../games/halo/assets/media/bitmap_catalog.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    FILE *file = argc == 2 ? fopen(argv[1], "rb") : NULL;
    if (!file) return 2;
    if (fseek(file, 0, SEEK_END) != 0) { fclose(file); return 2; }
    long length = ftell(file);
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
    }
    chupa_glb_motion_free(&motion);
    chupa_glb_free(&scene);
    free(data);
    return status;
}
