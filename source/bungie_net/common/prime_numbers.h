/*
PRIME_NUMBERS.H

header included in hcex build.
*/

#ifndef __PRIME_NUMBERS_H
#define __PRIME_NUMBERS_H
#include <stdint.h>
#pragma once

/* ---------- constants */

/* ---------- macros */

/* ---------- structures */

struct qword_value;

/* ---------- prototypes/PRIME_NUMBERS.C */

uint32_t randomprime(
	uint32_t maximum);

void probable_prime64(
	struct qword_value *result);

/* ---------- globals */

/* ---------- public code */

#endif // __PRIME_NUMBERS_H
