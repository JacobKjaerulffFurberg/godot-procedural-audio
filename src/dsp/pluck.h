#ifndef SYNTH_PLUCK_H
#define SYNTH_PLUCK_H

#include <vector>

#include "denorm.h"
#include "noise.h"

namespace synth {

// Karplus-Strong plucked string. Excite with a noise burst on trigger, then
// recirculate a delay line through a one-pole low-pass (the "damping"). Cheap and
// distinctive — great for plucks, mallets, kalimba, and percussive game hits.
class KarplusStrong {
public:
	void prepare(double sr) {
		sr_ = sr;
		buf_.assign(static_cast<int>(sr / 20.0) + 4, 0.0f); // down to ~20 Hz
		len_ = 2;
		idx_ = 0;
		last_ = 0.0f;
		rng_.seed(0x51ED7700u);
	}

	void set_damping(float d) { damping_ = d < 0.0f ? 0.0f : (d > 1.0f ? 1.0f : d); }

	// Re-excite the string at [freq] Hz.
	void pluck(float freq) {
		if (freq < 20.0f) {
			freq = 20.0f;
		}
		int n = static_cast<int>(sr_ / freq);
		const int size = static_cast<int>(buf_.size());
		if (n < 2) {
			n = 2;
		} else if (n >= size) {
			n = size - 1;
		}
		len_ = n;
		idx_ = 0;
		last_ = 0.0f;
		for (int i = 0; i < len_; ++i) {
			buf_[i] = rng_.process();
		}
	}

	inline float process() {
		const float cur = buf_[idx_];
		// One-pole low-pass average; more damping = faster decay / duller tone.
		const float a = 0.5f - 0.49f * damping_;
		const float filtered = flush_denorm(cur * (1.0f - a) + last_ * a);
		last_ = filtered;
		buf_[idx_] = filtered * 0.999f; // gentle global decay
		if (++idx_ >= len_) {
			idx_ = 0;
		}
		return cur;
	}

private:
	double sr_ = 48000.0;
	std::vector<float> buf_;
	int len_ = 2;
	int idx_ = 0;
	float last_ = 0.0f;
	float damping_ = 0.5f;
	Noise rng_;
};

} // namespace synth

#endif // SYNTH_PLUCK_H
