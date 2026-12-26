#ifndef CHUPA_AUDIO_BLOOD_ABI_H
#define CHUPA_AUDIO_BLOOD_ABI_H
#include <stdint.h>
float chupa_blood_audio_lerp(float a, float b, float fraction);
float chupa_blood_audio_sinc_weight(double distance, double radius, double cutoff, double beta);
#endif
