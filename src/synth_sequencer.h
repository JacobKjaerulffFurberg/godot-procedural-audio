#ifndef SYNTH_SEQUENCER_H
#define SYNTH_SEQUENCER_H

#include "synth_module.h"

namespace godot {

// Handle to a Sequencer module. Exposes gate / swing as properties plus
// set_step(). Tempo is global (SynthEngine.set_global G_BPM) and the transport
// (play/stop) lives on SynthEngine.
class SynthSequencer : public SynthModule {
	GDCLASS(SynthSequencer, SynthModule)

protected:
	static void _bind_methods();

	float gate = 0.5f;
	float swing = 0.0f;

public:
	void set_gate(double v);
	double get_gate() const { return gate; }
	void set_swing(double v);
	double get_swing() const { return swing; }

	// Configure one step: active flag and MIDI note.
	void set_step(int index, bool on, int note);

	// Loop length in steps (1..32).
	void set_length(int steps);

	// Fill the pattern with a Euclidean rhythm: [param pulses] hits spread as
	// evenly as possible over [param steps] steps, shifted by [param rotation],
	// all playing [param note]. Sets the loop length to [param steps] too.
	void fill_euclid(int pulses, int steps, int rotation, int note);
};

} // namespace godot

#endif // SYNTH_SEQUENCER_H
