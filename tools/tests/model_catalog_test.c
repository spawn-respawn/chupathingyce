/* A model with a forward parent reference and a graph with one clip. */
#include "../../games/halo_chupa/model_catalog.h"
#include "../../games/halo/assets/media/v5/banks.h"
#include <assert.h>

int main(void)
{
    enum { MODEL = 36+4*32, NODES = MODEL+232, GRAPH = NODES+3*156,
           ROOT = GRAPH+128, CLIP = ROOT+64, PAYLOAD = CLIP+180 };
    const uint32_t base = 0x803a6000u;
    unsigned char tags[PAYLOAD+8] = {0};
    bank_put_u32(tags,base+36);
    bank_put_u32(tags+12,4);
    memcpy(tags+32,"sgatedom",8);
    bank_put_u32(tags+36+20,base+MODEL);
    memcpy(tags+68,"rtna",4);
    bank_put_u32(tags+68+20,base+GRAPH);
    /* A non-rig gap followed by another graph sharing its source block. */
    memcpy(tags+132,tags+68,32);
    bank_put_u32(tags+MODEL+184,3);
    bank_put_u32(tags+MODEL+188,base+NODES);
    for (unsigned i=0; i<3; i++) {
        unsigned char *node = tags+NODES+156*i;
        memset(node,'a'+i,32);
        bank_put_u32(node+36,i == 0 ? UINT16_MAX : i == 1 ? 2 : 0);
        bank_put_u32(node+40,0x3f000000); /* 0.5 */
        bank_put_u32(node+64,0x3f800000); /* identity quaternion */
    }
    bank_put_u32(tags+GRAPH+104,1);
    bank_put_u32(tags+GRAPH+108,base+ROOT);
    bank_put_u32(tags+GRAPH+116,1);
    bank_put_u32(tags+GRAPH+120,base+CLIP);
    memcpy(tags+CLIP,"loop",4);
    tags[CLIP+34] = 2;
    tags[CLIP+36] = 3;
    tags[CLIP+44] = 1;
    tags[CLIP+108] = 1;
    tags[CLIP+56] = tags[CLIP+57] = 255;
    bank_put_u32(tags+CLIP+140,2);
    bank_put_u32(tags+CLIP+152,base+PAYLOAD);
    bank_put_u32(tags+CLIP+160,6);
    bank_put_u32(tags+CLIP+172,base+PAYLOAD+2);
    memcpy(tags+PAYLOAD,"abcdefgh",8);

    struct chupa_rig_info rig;
    struct chupa_joint_info joint;
    struct chupa_clip_info clip;
    assert(model_catalog_open(tags,sizeof(tags)));
    assert(!model_catalog_open(tags,sizeof(tags)));
    assert(chupa_rig_info(0,&rig) && rig.kind == CHUPA_MODEL_RIG && rig.joints == 3 && !rig.clips);
    assert(chupa_joint_info(0,1,&joint) && joint.parent == 2 && strlen(joint.name) == 32);
    assert(joint.translation[0] == 0.5f && joint.rotation[3] == 1);
    assert(chupa_rig_info(1,&rig) && rig.kind == CHUPA_ANIMATION_GRAPH && rig.clips == 1);
    assert(chupa_joint_info(1,0,&joint) && joint.parent == -1);
    assert(!chupa_joint_info(0,3,&joint) && !chupa_rig_info(UINT32_MAX,&rig));
    assert(!chupa_clip_info(0,0,&clip) && !chupa_clip_info(1,1,&clip));
    assert(chupa_clip_info(1,0,&clip) && clip.frames == 2 && clip.next == -1 && !strcmp(clip.name,"loop"));
    assert(clip.rotation_mask[0] == 1 && !clip.translation_mask[0]);
    assert(!chupa_rig_info(2,&rig) && !chupa_clip_info(2,0,&clip));
    assert(chupa_clip_info(3,0,&clip) && !strcmp(clip.name,"loop"));
    assert(chupa_joint_info(3,0,&joint) && joint.parent == -1 && !joint.name[0]);
    unsigned char out[6] = {0};
    assert(!chupa_clip_read(1,0,CHUPA_CLIP_INFO,out,sizeof(out)));
    assert(!chupa_clip_read(1,0,CHUPA_CLIP_STREAMS,out,sizeof(out)));
    assert(!chupa_clip_read(1,0,CHUPA_CLIP_FRAMES,out,5) && !out[0]);
    assert(chupa_clip_read(1,0,CHUPA_CLIP_DEFAULTS,out,2) && !memcmp(out,"ab",2));
    assert(chupa_clip_read(1,0,CHUPA_CLIP_FRAMES,out,6) && !memcmp(out,"cdefgh",6));
    model_catalog_close();
    assert(!chupa_rig_info(0,&rig) && !chupa_clip_read(1,0,CHUPA_CLIP_FRAMES,out,6));

    /* Reject truncation, an invalid link, and a parent cycle without partial publication. */
    assert(!model_catalog_open(tags,sizeof(tags)-1));
    assert(!chupa_joint_info(0,0,&joint));
    tags[CLIP+56] = tags[CLIP+57] = 1;
    assert(!model_catalog_open(tags,sizeof(tags)));
    tags[CLIP+56] = tags[CLIP+57] = 255;
    tags[CLIP+58] = 1; /* Too short for the compressed stream header. */
    assert(!model_catalog_open(tags,sizeof(tags)));
    tags[CLIP+58] = 0;
    tags[NODES+2*156+36] = 1;
    assert(!model_catalog_open(tags,sizeof(tags)));
    tags[NODES+2*156+36] = 0;
    tags[GRAPH+104] = 0;
    assert(model_catalog_open(tags,sizeof(tags)));
    assert(chupa_rig_info(1,&rig) && !rig.joints && rig.clips == 1);
    assert(chupa_clip_info(1,0,&clip) && clip.joints == 1);
    model_catalog_close();
    return 0;
}
