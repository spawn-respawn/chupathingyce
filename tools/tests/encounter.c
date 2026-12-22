#include "../../games/halo/main/preview/encounter.h"
#include <assert.h>
#include <stdio.h>

int main(void)
{
    unsigned char data[2048];
    struct bsp_view bsp;
    size_t size = fread(data,1,sizeof(data),stdin);
    assert(bsp_open(&bsp,data,size)); /* test_bsp_motion: floor plus wall at x=2 */
    struct encounter e = {.active=true, .pickup={.2,0,0}, .target={3,0,0}, .radius=.2, .height=.7,
        .damage=10, .shield=5, .health=15, .range=10, .speed=.5, .interval=3, .rounds=4};
    struct bsp_point eye = {0,0,.5};
    assert(encounter_step(&e,&bsp,eye,0,0,false,true) && e.rounds == 4);
    assert(encounter_step(&e,&bsp,eye,0,0,true,false) && e.equipped);
    assert(encounter_step(&e,&bsp,eye,0,0,false,true));
    assert(e.rounds == 3 && e.shield == 5); /* wall */
    e.target.x = 1;
    assert(encounter_step(&e,&bsp,eye,0,0,false,true) && e.rounds == 3); /* cooldown */
    assert(encounter_step(&e,&bsp,eye,0,0,false,false));
    assert(encounter_step(&e,&bsp,eye,1.5,0,false,true) && e.rounds == 2 && e.shield == 5); /* miss */
    assert(encounter_blocks(&e,e.target,.12,.3));
    for (int i=0; i<3; i++) assert(encounter_step(&e,&bsp,eye,0,0,false,true));
    assert(e.rounds == 1 && e.shield == 0 && e.health == 10);
    for (int i=0; i<6; i++) assert(encounter_step(&e,&bsp,eye,0,0,false,true));
    assert(e.rounds == 0 && e.health == 0 && !encounter_blocks(&e,e.target,.12,.3));
    struct chupa_draw_pose poses[3] = {0};
    e.poses = poses;
    for (int i=0; i<3; i++) { e.first[i] = i; e.length[i] = 1; }
    encounter_pose(&e,(struct chupa_camera3){0});
    assert(poses[0].hidden && poses[1].hidden && !poses[2].hidden);
    return 0;
}
