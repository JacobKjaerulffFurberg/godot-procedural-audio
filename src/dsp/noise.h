#ifndef SYNTH_NOISE_H
#define SYNTH_NOISE_H

#include <cstdint>

namespace synth {

// White noise via xorshift32. Audio-thread only. Seed each instance differently
// so stacked voices don't produce correlated (louder) noise.
class Noise {
public:
	void seed(uint32_t s) { state_ = s ? s : 0x1234567u; }

	inline float process() {
		state_ ^= state_ << 13;
		state_ ^= state_ >> 17;
		state_ ^= state_ << 5;
		return static_cast<float>(static_cast<int32_t>(state_)) * (1.0f / 2147483648.0f);
	}

	// color: 0 = white, 1 = pink (-3 dB/oct), 2 = brown (-6 dB/oct).
	inline float process_color(int color) {
		const float w = process();
		if (color == 1) {
			// Paul Kellet's economy pink-noise filter.
			b0_ = 0.99765f * b0_ + w * 0.0990460f;
			b1_ = 0.96300f * b1_ + w * 0.2965164f;
			b2_ = 0.57000f * b2_ + w * 1.0526913f;
			return (b0_ + b1_ + b2_ + w * 0.1848f) * 0.25f;
		} else if (color == 2) {
			brown_ += w * 0.02f;
			if (brown_ > 1.0f) {
				brown_ = 1.0f;
			} else if (brown_ < -1.0f) {
				brown_ = -1.0f;
			}
			return brown_ * 3.0f;
		}
		return w;
	}

private:
	uint32_t state_ = 0x1234567u;
	float b0_ = 0.0f, b1_ = 0.0f, b2_ = 0.0f; // pink filter state
	float brown_ = 0.0f;                       // brown integrator state
};

} // namespace synth

#endif // SYNTH_NOISE_H
