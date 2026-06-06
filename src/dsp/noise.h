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

private:
	uint32_t state_ = 0x1234567u;
};

} // namespace synth

#endif // SYNTH_NOISE_H
