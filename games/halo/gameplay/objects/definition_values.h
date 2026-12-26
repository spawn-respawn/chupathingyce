#ifndef HALO_DEFINITION_VALUES_H
#define HALO_DEFINITION_VALUES_H

/* Value-only contract between Halo gameplay and either resource provider.
 * No tag headers or host-width longs. Indices are full 32-bit game datums. */
struct item_values {
    float scale;
    short hud_message_index, hud_message_value_scale;
    unsigned int weapon_flags; /* zero for non-weapon items */
};

struct equipment_values {
    short powerup_type, grenade_type;
    float powerup_time;
    int pickup_sound;
};

struct machine_values {
    short type;
    unsigned short flags;
    short elevator_node_index;
    int door_open_ticks;
    float activation_radius, depowered_velocity, powered_velocity;
};

unsigned char item_read(int index, struct item_values *out);
unsigned char equipment_read(int index, struct equipment_values *out);
unsigned char machine_read(int index, struct machine_values *out);

#endif
