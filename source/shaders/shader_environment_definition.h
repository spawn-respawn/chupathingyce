#ifndef SHADER_ENVIRONMENT_DEFINITION_H
#define SHADER_ENVIRONMENT_DEFINITION_H

#include "cseries.h"
#include "shaders/shader_definitions.h"

#define SHADER_ENVIRONMENT_GROUP_TAG 'senv'

enum
{
	_shader_environment_alpha_tested_bit = 0,
	_shader_environment_bump_map_is_specular_mask_bit,
	_shader_environment_true_atmospheric_fog_bit,
};

enum
{
	_shader_environment_diffuse_rescale_detail_maps_bit = 0,
	_shader_environment_diffuse_rescale_bump_map_bit,
};

enum
{
	_shader_environment_type_normal = 0,
	_shader_environment_type_blended,
	_shader_environment_type_blended_base_specular,
	NUMBER_OF_SHADER_ENVIRONMENT_TYPES,
};

enum
{
	_detail_map_function_double_biased_multiply = 0,
	_detail_map_function_multiply,
	_detail_map_function_double_biased_add,
	NUMBER_OF_DETAIL_MAP_FUNCTIONS,
};

struct shader_environment_diffuse_properties
{
	word flags;
	short pad02;
	byte reserved04[0x18];
	struct tag_reference base_map;
	byte reserved2C[0x18];
	short detail_map_function;
	short pad46;
	real primary_detail_map_scale;
	struct tag_reference primary_detail_map;
	real secondary_detail_map_scale;
	struct tag_reference secondary_detail_map;
	byte reserved70[0x18];
	short micro_detail_map_function;
	short pad8A;
	real micro_detail_map_scale;
	struct tag_reference micro_detail_map;
	real_rgb_color material_color;
	byte reservedAC[0xC];
	real bump_map_scale;
	struct tag_reference bump_map;
	real_vector2d runtime_bump_map_scale;
	byte reservedD4[0x10];
	short u_animation_function;
	short pad_u_animation;
	real u_animation_period;
	real u_animation_scale;
	short v_animation_function;
	short pad_v_animation;
	real v_animation_period;
	real v_animation_scale;
	byte reservedFC[0x18];
};

struct shader_environment_self_illumination_properties
{
	word flags;
	short pad02;
	byte reserved04[0x18];
	real_rgb_color primary_on_color;
	real_rgb_color primary_off_color;
	short primary_animation_function;
	short pad36;
	real primary_animation_period;
	real primary_animation_phase;
	byte reserved40[0x18];
	real_rgb_color secondary_on_color;
	real_rgb_color secondary_off_color;
	short secondary_animation_function;
	short pad72;
	real secondary_animation_period;
	real secondary_animation_phase;
	byte reserved7C[0x18];
	real_rgb_color plasma_on_color;
	real_rgb_color plasma_off_color;
	short plasma_animation_function;
	short padAE;
	real plasma_animation_period;
	real plasma_animation_phase;
	byte reservedB8[0x18];
	real map_scale;
	struct tag_reference map;
};

struct shader_environment_reflection_properties
{
	word flags;
	short type;
	real lightmap_brightness_scale;
	int32_t unused1[7];
	real view_perpendicular_brightness;
	real view_parallel_brightness;
	int32_t unused2[4];
	real mirror_index_of_refraction;
	real mirror_depth;
	int32_t unused3[4];
	struct tag_reference cube_map;
	int32_t unused4[4];
};

enum
{
	_shader_environment_specular_overbright_bit = 0,
	_shader_environment_specular_extra_shiny_bit,
	_shader_environment_specular_lightmap_bit,
};

struct shader_environment_specular_properties
{
	word flags;
	short type;
	int32_t unused04[4];
	real brightness;
	int32_t unused18[5];
	real_rgb_color view_perpendicular_color;
	real_rgb_color view_parallel_color;
	int32_t unused44[4];
};

struct shader_environment_properties
{
	word flags;
	short type;
	real lens_flare_spacing;
	struct tag_reference lens_flare;
	int32_t unused[11];
	struct shader_environment_diffuse_properties diffuse;
	struct shader_environment_self_illumination_properties self_illumination;
	byte reserved23C[0x18];
	struct shader_environment_specular_properties specular;
	struct shader_environment_reflection_properties reflection;
};

struct shader_environment_definition
{
	struct shader shader;
	struct shader_environment_properties environment;
};

typedef char shader_environment_diffuse_layout[
	offsetof(struct shader_environment_definition, environment.diffuse) == 0x6c ? 1 : -1];
typedef char shader_environment_animation_layout[
	offsetof(struct shader_environment_definition, environment.diffuse.u_animation_period) == 0x154 ? 1 : -1];
typedef char shader_environment_reflection_layout[
	offsetof(struct shader_environment_definition, environment.reflection.flags) == 0x2d0 ? 1 : -1];

#endif
