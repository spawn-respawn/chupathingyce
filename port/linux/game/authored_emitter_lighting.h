#ifndef AUTHORED_EMITTER_LIGHTING_H
#define AUTHORED_EMITTER_LIGHTING_H
#include <stdint.h>

/* Exact object/light pairs; zero means the stock submission is untouched. */
int authored_emitter_lighting_enabled(void);
int authored_emitter_lighting_category_enabled(int category);
int authored_emitter_lighting_profile(int32_t object, int32_t definition, float *scale);
void authored_emitter_lighting_forget(void);

#endif
