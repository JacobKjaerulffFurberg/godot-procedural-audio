#ifndef SYNTH_FILTER_H
#define SYNTH_FILTER_H

#include <cmath>

namespace synth {

// Zavalishin TPT state-variable filter (low-pass output). Stable under
// per-sample cutoff modulation, which is what makes it good for synth filters.
// Audio-thread only.
class SVF {
public:
	void set_sample_rate(double sr) { sample_rate_ = sr > 0.0 ? sr : 48000.0; }
	void reset() { ic1_ = 0.0f; ic2_ = 0.0f; }

	enum Mode { LOWPASS = 0, HIGHPASS = 1, BANDPASS = 2, NOTCH = 3 };

	// cutoff in Hz, res in [0, 1) (approaches self-oscillation near 1). mode picks
	// which of the TPT filter's simultaneous outputs to return.
	inline float process(float x, float cutoff, float res, int mode) {
		const float nyq = static_cast<float>(sample_rate_ * 0.49);
		if (cutoff < 20.0f) {
			cutoff = 20.0f;
		} else if (cutoff > nyq) {
			cutoff = nyq;
		}

		const float g = std::tan(kPi * cutoff / static_cast<float>(sample_rate_));
		const float k = 2.0f - 1.99f * res; // res 0..1 -> k 2..0.01
		const float a1 = 1.0f / (1.0f + g * (g + k));
		const float a2 = g * a1;

		const float v1 = a1 * ic1_ + a2 * (x - ic2_);
		const float v2 = ic2_ + g * v1;
		ic1_ = 2.0f * v1 - ic1_;
		ic2_ = 2.0f * v2 - ic2_;

		const float lp = v2;
		const float bp = v1;
		const float hp = x - k * v1 - v2;
		switch (mode) {
			case HIGHPASS: return hp;
			case BANDPASS: return bp;
			case NOTCH: return hp + lp;
			default: return lp;
		}
	}

	// Back-compat: plain low-pass.
	inline float process_lp(float x, float cutoff, float res) {
		return process(x, cutoff, res, LOWPASS);
	}

private:
	static constexpr float kPi = 3.14159265358979323846f;

	double sample_rate_ = 48000.0;
	float ic1_ = 0.0f;
	float ic2_ = 0.0f;
};

} // namespace synth

#endif // SYNTH_FILTER_H
