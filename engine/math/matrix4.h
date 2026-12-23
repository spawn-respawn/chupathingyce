#ifndef CHUPA_MATH_MATRIX4_H
#define CHUPA_MATH_MATRIX4_H

#include <stddef.h>

#ifdef CHUPA_BLOOD_MATH
#include "blood_abi.h"
#endif

struct chupa_matrix4 { float m[16]; };

/* Column-major. The output must not alias either input. */
static inline void chupa_matrix_product(const float a[16], const float b[16], float out[16])
{
#ifdef CHUPA_BLOOD_MATH
	chupa_blood_math_matrix4_product(a, 16, b, 16, out, 16);
#else
	for (size_t col = 0; col < 16; col += 4)
		for (size_t row = 0; row < 4; row++)
			out[col+row] = a[row]*b[col] + a[row+4]*b[col+1] + a[row+8]*b[col+2] + a[row+12]*b[col+3];
#endif
}

#endif
