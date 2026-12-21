/*
RASTERIZER_XBOX_PIXEL_SHADER.H

Complete Xbox pixel-shader state shared by the backend and shader builders.
*/

#ifndef __RASTERIZER_XBOX_PIXEL_SHADER_H
#define __RASTERIZER_XBOX_PIXEL_SHADER_H
#include <stdint.h>
#pragma once

struct pixel_shader_definition
{
	uint32_t alpha_inputs[8];
	uint32_t final_combiner_inputs_abcd;
	uint32_t final_combiner_inputs_efg;
	uint32_t constant_0[8];
	uint32_t constant_1[8];
	uint32_t alpha_outputs[8];
	uint32_t rgb_inputs[8];
	uint32_t compare_mode;
	uint32_t final_combiner_constant_0;
	uint32_t final_combiner_constant_1;
	uint32_t rgb_outputs[8];
	uint32_t combiner_count;
	uint32_t texture_modes;
	uint32_t dot_mapping;
	uint32_t input_texture;
	uint32_t c0_mapping;
	uint32_t c1_mapping;
	uint32_t final_combiner_constants;
};

#endif /* __RASTERIZER_XBOX_PIXEL_SHADER_H */
