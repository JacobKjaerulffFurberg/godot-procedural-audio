#ifndef SYNTH_MIXER_H
#define SYNTH_MIXER_H

namespace synth {

// Weighted sum of sources. Kept as its own module for the future patch graph.
struct Mixer {
	static inline float mix2(float a, float la, float b, float lb) {
		return a * la + b * lb;
	}
};

} // namespace synth

#endif // SYNTH_MIXER_H
