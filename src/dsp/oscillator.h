#ifndef SYNTH_OSCILLATOR_H
#define SYNTH_OSCILLATOR_H

#include <cmath>

namespace synth {

// Band-limited oscillator (PolyBLEP). Audio-thread only: no allocation, no locks.
// Frequency is one-pole smoothed so control changes don't click.
class Oscillator {
public:
	enum Waveform { SINE = 0, SAW = 1, SQUARE = 2, PULSE = 3 };

	void set_sample_rate(double sr) {
		sample_rate_ = sr > 0.0 ? sr : 48000.0;
	}

	void set_frequency(float hz) { target_freq_ = hz; } // glides (portamento)
	void reset_frequency(float hz) { freq_ = hz; target_freq_ = hz; } // snaps instantly
	void set_waveform(int w) { waveform_ = w; }
	void set_pulse_width(float pw) { pulse_width_ = pw < 0.02f ? 0.02f : (pw > 0.98f ? 0.98f : pw); }
	void reset() { phase_ = 0.0; }

	inline float process() {
		// Smooth toward the target frequency (~ a few ms glide, removes zipper noise).
		freq_ += (target_freq_ - freq_) * kSmooth;

		const double dt = freq_ / sample_rate_; // phase increment per sample
		float out = 0.0f;

		switch (waveform_) {
			case SAW: {
				out = 2.0f * static_cast<float>(phase_) - 1.0f;
				out -= poly_blep(phase_, dt);
			} break;

			case SQUARE: {
				out = phase_ < 0.5 ? 1.0f : -1.0f;
				out += poly_blep(phase_, dt);
				double t2 = phase_ + 0.5;
				if (t2 >= 1.0) {
					t2 -= 1.0;
				}
				out -= poly_blep(t2, dt);
			} break;

			case PULSE: {
				const double w = pulse_width_;
				out = phase_ < w ? 1.0f : -1.0f;
				out += poly_blep(phase_, dt);
				double t2 = phase_ + (1.0 - w);
				if (t2 >= 1.0) {
					t2 -= 1.0;
				}
				out -= poly_blep(t2, dt);
			} break;

			case SINE:
			default:
				out = static_cast<float>(std::sin(phase_ * kTwoPi));
				break;
		}

		phase_ += dt;
		if (phase_ >= 1.0) {
			phase_ -= 1.0;
		}
		return out;
	}

private:
	// PolyBLEP residual to band-limit the discontinuity at a phase wrap.
	static inline float poly_blep(double t, double dt) {
		if (t < dt) {
			t /= dt;
			return static_cast<float>(t + t - t * t - 1.0);
		} else if (t > 1.0 - dt) {
			t = (t - 1.0) / dt;
			return static_cast<float>(t * t + t + t + 1.0);
		}
		return 0.0f;
	}

	static constexpr double kTwoPi = 6.283185307179586;
	static constexpr float kSmooth = 0.002f;

	double sample_rate_ = 48000.0;
	double phase_ = 0.0;
	float freq_ = 220.0f;
	float target_freq_ = 220.0f;
	float pulse_width_ = 0.5f;
	int waveform_ = SINE;
};

} // namespace synth

#endif // SYNTH_OSCILLATOR_H
