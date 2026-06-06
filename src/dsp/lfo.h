#ifndef SYNTH_LFO_H
#define SYNTH_LFO_H

#include <cmath>

namespace synth {

// Low-frequency oscillator, bipolar output [-1, 1]. Audio-thread only.
class LFO {
public:
	enum Waveform { SINE = 0, TRIANGLE = 1, SAW = 2, SQUARE = 3 };

	void set_sample_rate(double sr) { sample_rate_ = sr > 0.0 ? sr : 48000.0; }
	void set_rate(float hz) { rate_ = hz; }
	void set_waveform(int w) { waveform_ = w; }
	void retrigger() { phase_ = 0.0; }

	inline float process() {
		const double dt = rate_ / sample_rate_;
		float out = 0.0f;
		switch (waveform_) {
			case TRIANGLE:
				out = static_cast<float>(4.0 * std::fabs(phase_ - 0.5) - 1.0);
				break;
			case SAW:
				out = static_cast<float>(2.0 * phase_ - 1.0);
				break;
			case SQUARE:
				out = phase_ < 0.5 ? 1.0f : -1.0f;
				break;
			case SINE:
			default:
				out = static_cast<float>(std::sin(phase_ * 6.283185307179586));
				break;
		}
		phase_ += dt;
		if (phase_ >= 1.0) {
			phase_ -= 1.0;
		}
		return out;
	}

private:
	double sample_rate_ = 48000.0;
	double phase_ = 0.0;
	float rate_ = 5.0f;
	int waveform_ = SINE;
};

} // namespace synth

#endif // SYNTH_LFO_H
