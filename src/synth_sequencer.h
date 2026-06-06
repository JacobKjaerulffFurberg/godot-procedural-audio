#ifndef SYNTH_SEQUENCER_H
#define SYNTH_SEQUENCER_H

#include "synth_module.h"

namespace godot {

// Handle to a Sequencer module. Exposes bpm / gate / swing as properties plus
// set_step(). Transport (play/stop) is global and lives on SynthEngine.
class SynthSequencer : public SynthModule {
	GDCLASS(SynthSequencer, SynthModule)

protected:
	static void _bind_methods();

	float bpm = 120.0f;
	float gate = 0.5f;
	float swing = 0.0f;

public:
	void set_bpm(double v);
	double get_bpm() const { return bpm; }
	void set_gate(double v);
	double get_gate() const { return gate; }
	void set_swing(double v);
	double get_swing() const { return swing; }

	// Configure one step: active flag and MIDI note.
	void set_step(int index, bool on, int note);
};

} // namespace godot

#endif // SYNTH_SEQUENCER_H
