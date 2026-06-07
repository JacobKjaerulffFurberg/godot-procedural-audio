#ifndef SYNTH_DENORM_H
#define SYNTH_DENORM_H

#include <cmath>

// x86 hardware flush-to-zero / denormals-are-zero. Set once on the audio thread
// (MXCSR is per-thread) so all SSE float math skips the denormal slow path.
#if defined(__SSE3__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
#include <pmmintrin.h>
#include <xmmintrin.h>
#define SYNTH_HAS_SSE_DENORM 1
#endif

namespace synth {

inline void enable_flush_denormals() {
#ifdef SYNTH_HAS_SSE_DENORM
	_MM_SET_FLUSH_ZERO_MODE(_MM_FLUSH_ZERO_ON);
	_MM_SET_DENORMALS_ZERO_MODE(_MM_DENORMALS_ZERO_ON);
#endif
}

// Portable per-sample flush for feedback state on platforms without FTZ/DAZ
// (ARM, wasm). Sustained reverb/delay tails decay through the denormal range,
// where unflushed math costs 10-100x CPU.
static inline float flush_denorm(float x) {
	return std::fabs(x) < 1e-18f ? 0.0f : x;
}

} // namespace synth

#endif // SYNTH_DENORM_H
