#include "../../games/halo_chupa/object_catalog.h"
#include "../../games/halo_chupa/banks.h"
#include <assert.h>

int main(void)
{
    enum { OBJECT = 36+3*32 };
    unsigned char tags[OBJECT+804] = {0};
    const uint32_t base = 0x803a6000u, model = 0xe1720001u, graph = 0xe1740002u;
    bank_put_u32(tags,base+36);
    bank_put_u32(tags+12,3);
    memcpy(tags+32,"sgatihevtinuejbo",16);
    bank_put_u32(tags+36+20,base+OBJECT);
    memcpy(tags+68,"edom",4);
    bank_put_u32(tags+68+12,model);
    memcpy(tags+100,"rtna",4);
    bank_put_u32(tags+100+12,graph);
    unsigned char *p = tags+OBJECT;
    p[0] = 1;
    bank_put_u32(p+4,0x40000000);
    bank_put_u32(p+12,0xbf800000);
    bank_put_u32(p+28,0x3f000000);
    bank_put_u32(p+52,model);
    bank_put_u32(p+68,graph);
    bank_put_u32(p+124,UINT32_MAX);
    bank_put_u32(p+140,UINT32_MAX);
    struct chupa_object_info info;
    assert(object_catalog_open(tags,sizeof(tags)));
    bank_put_u32(p+52,graph); /* No live pointers back to the input. */
    assert(chupa_object_info(0,&info) && info.model == 1 && info.animation_graph == 2);
    assert(info.type == 1 && info.radius == 2 && info.center[1] == -1 && info.origin[2] == .5f);
    assert(info.collision_model == UINT32_MAX && info.physics == UINT32_MAX);
    assert(!chupa_object_info(1,&info) && !chupa_object_info(0,NULL));
    object_catalog_close();
    assert(!chupa_object_info(0,&info));
    assert(!object_catalog_open(tags,sizeof(tags))); /* wrong resource class */
    bank_put_u32(p+52,model ^ 0x10000u);
    assert(!object_catalog_open(tags,sizeof(tags))); /* stale identifier */
    bank_put_u32(p+52,model);
    assert(!object_catalog_open(tags,OBJECT+143));
    bank_put_u32(p+4,0x7fc00000);
    assert(!object_catalog_open(tags,sizeof(tags)));
    assert(!chupa_object_info(0,&info));

    struct chupa_equipment_info equipment;
    struct chupa_device_info device;
    bank_put_u32(p+4,0x40000000);
    memcpy(tags+36,"piqemeti",8);
    p[0] = 3;
    const uint32_t id = 0xe1700000u;
    bank_put_u32(tags+36+12,id);
    p[776] = 5;
    p[778] = p[779] = 0xff;
    bank_put_u32(p+780,0x3f800000);
    bank_put_u32(p+796,UINT32_MAX);
    assert(object_catalog_open(tags,sizeof(tags)));
    assert(chupa_equipment_info(0,&equipment) && equipment.powerup_type == 5);
    assert(equipment.duration_seconds == 1 && equipment.pickup_sound == UINT32_MAX);
    uint32_t sound;
    assert(chupa_equipment_for_datum(id,&equipment,&sound));
    assert(sound == UINT32_MAX && equipment.grenade_type == -1);
    assert(!chupa_equipment_for_datum(id ^ 0x10000u,&equipment,&sound));
    assert(!chupa_equipment_for_datum(0,&equipment,&sound));
    assert(!chupa_device_info(0,&device));
    object_catalog_close();
    assert(!chupa_equipment_for_datum(id,&equipment,&sound));
    memcpy(tags+100,"!dns",4);
    bank_put_u32(p+68,UINT32_MAX);
    bank_put_u32(p+796,graph);
    p[776] = 6;
    p[778] = 1;
    p[779] = 0;
    assert(object_catalog_open(tags,sizeof(tags)));
    assert(chupa_equipment_for_datum(id,&equipment,&sound));
    assert(equipment.grenade_type == 1 && equipment.pickup_sound == 2 && sound == graph);
    object_catalog_close();
    assert(!object_catalog_open(tags,OBJECT+799));
    bank_put_u32(p+796,model);
    assert(!object_catalog_open(tags,sizeof(tags))); /* pickup sound must be audio */
    bank_put_u32(p+796,UINT32_MAX);
    bank_put_u32(p+780,0x7f800000);
    assert(!object_catalog_open(tags,sizeof(tags)));

    memcpy(tags+36,"hcamived",8);
    p[0] = 7;
    bank_put_u32(p+640,0x3e800000);
    bank_put_u32(p+648,0x3f000000);
    bank_put_u32(p+656,0x00040002);
    p[746] = 9;
    bank_put_u32(p+800,45);
    bank_put_u32(p+380+4,0x3f800000);
    bank_put_u32(p+380+132,0x3f000000);
    bank_put_u32(p+380+160,0x40000000);
    assert(object_catalog_open(tags,sizeof(tags)));
    assert(chupa_device_info(0,&device) && device.activation_radius == 2);
    assert(device.power_seconds == 1 && device.delay_seconds == .5f);
    struct chupa_machine_info machine;
    assert(chupa_machine_for_datum(id,&machine));
    assert(machine.type == 2 && machine.flags == 4 && machine.elevator_node == 9);
    assert(machine.activation_radius == 2 && machine.door_open_ticks == 45);
    assert(machine.depowered_velocity == .25f && machine.powered_velocity == .5f);
    assert(!chupa_machine_for_datum(id ^ 0x10000u,&machine));
    assert(!chupa_equipment_info(0,&equipment));
    object_catalog_close();
    assert(!chupa_device_info(0,&device));
    assert(!chupa_machine_for_datum(id,&machine));
    assert(!object_catalog_open(tags,OBJECT+803));
    bank_put_u32(p+648,0x7fc00000);
    assert(!object_catalog_open(tags,sizeof(tags)));
    memcpy(tags+36,"lrtc",4);
    p[0] = 8;
    assert(object_catalog_open(tags,OBJECT+544));
    assert(chupa_device_info(0,&device) && !chupa_machine_for_datum(id,&machine));
    object_catalog_close();
    assert(!object_catalog_open(tags,OBJECT+543));
    return 0;
}
