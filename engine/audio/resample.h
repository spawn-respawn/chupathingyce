#ifndef CHUPA_AUDIO_RESAMPLE_H
#define CHUPA_AUDIO_RESAMPLE_H

#include <math.h>
#ifdef CHUPA_BLOOD_AUDIO
#include "blood_abi.h"
static inline float chupa_audio_lerp(float a, float b, float fraction) { return chupa_blood_audio_lerp(a, b, fraction); }
static inline float chupa_audio_sinc_weight(double distance, double radius, double cutoff, double beta) { return chupa_blood_audio_sinc_weight(distance, radius, cutoff, beta); }
#else

static inline float chupa_audio_lerp(float a, float b, float fraction)
{
	return a + (b - a) * fraction;
}

static inline double chupa_audio_bessel_i0(double x)
{
	double sum = 1.0, term = 1.0;
	for (int k = 1; k < 64 && term > 1.0e-12 * sum; ++k)
	{
		term *= (x / (2.0 * k)) * (x / (2.0 * k));
		sum += term;
	}
	return sum;
}

/* Kaiser-windowed low-pass tap; distance and radius are measured in source
 * frames. Expects finite radius > 0, 0 < cutoff <= 1, and 0 <= beta <= 16. */
static inline float chupa_audio_sinc_weight(double distance, double radius, double cutoff, double beta)
{
	double edge = distance / radius;
	if (fabs(edge) > 1.0)
		return 0.0f;

	double angle = 3.14159265358979 * cutoff * distance;
	double sinc = angle != 0.0 ? sin(angle) / angle : 1.0;
	double window = chupa_audio_bessel_i0(beta * sqrt(1.0 - edge * edge)) / chupa_audio_bessel_i0(beta);
	return (float)(cutoff * sinc * window);
}

#endif
#endif
