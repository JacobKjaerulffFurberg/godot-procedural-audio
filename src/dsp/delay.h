#ifndef SYNTH_DELAY_H
#define SYNTH_DELAY_H

#include <vector>

#include "denorm.h"

namespace synth {

// Stereo ping-pong delay with a damped feedback path. Mono in -> stereo out.
// Buffers allocated in prepare(); audio-thread processing is alloc-free.
class StereoDelay {
public:
	void prepare(double sr, float max_seconds) {
		sample_rate_ = sr;
		int max = static_cast<int>(max_seconds * sr) + 4;
		if (max < 4) {
			max = 4;
		}
		bufL_.assign(max, 0.0f);
		bufR_.assign(max, 0.0f);
		write_ = 0;
		dampL_ = 0.0f;
		dampR_ = 0.0f;
	}

	void set_time(float seconds) { time_ = seconds; }
	void set_feedback(float f) { feedback_ = f; }
	void set_mix(float m) { mix_ = m; }

	void process_block(const float *in, float *outL, float *outR, int n) {
		const int size = static_cast<int>(bufL_.size());
		int d = static_cast<int>(time_ * sample_rate_);
		if (d < 1) {
			d = 1;
		} else if (d >= size) {
			d = size - 1;
		}
		const float a = 1.0f - kDamp * 0.9f; // one-pole feedback damping
		const float fb = feedback_;
		const float mix = mix_;

		for (int i = 0; i < n; ++i) {
			int r = write_ - d;
			if (r < 0) {
				r += size;
			}
			const float dl = bufL_[r];
			const float dr = bufR_[r];

			dampL_ = flush_denorm(dampL_ + (dl - dampL_) * a);
			dampR_ = flush_denorm(dampR_ + (dr - dampR_) * a);

			// Ping-pong: input enters left; left feeds right; right feeds back to left.
			bufL_[write_] = in[i] + dampR_ * fb;
			bufR_[write_] = dampL_ * fb;

			outL[i] = in[i] * (1.0f - mix) + dl * mix;
			outR[i] = in[i] * (1.0f - mix) + dr * mix;

			if (++write_ >= size) {
				write_ = 0;
			}
		}
	}

private:
	static constexpr float kDamp = 0.3f; // fixed high-freq damping in feedback

	double sample_rate_ = 48000.0;
	std::vector<float> bufL_;
	std::vector<float> bufR_;
	int write_ = 0;
	float dampL_ = 0.0f;
	float dampR_ = 0.0f;

	float time_ = 0.33f;
	float feedback_ = 0.4f;
	float mix_ = 0.0f;
};

} // namespace synth

#endif // SYNTH_DELAY_H
