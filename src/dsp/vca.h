#ifndef SYNTH_VCA_H
#define SYNTH_VCA_H

namespace synth {

// Voltage-controlled amplifier: output = input * control. Trivial, but kept as
// its own module so it becomes a node in the patch graph later.
struct VCA {
	static inline float process(float in, float cv) { return in * cv; }
};

} // namespace synth

#endif // SYNTH_VCA_H
