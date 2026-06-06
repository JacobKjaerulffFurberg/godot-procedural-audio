#ifndef SYNTH_GRAPH_MODULE_H
#define SYNTH_GRAPH_MODULE_H

#include <vector>

namespace synth {

// Module type ids. MUST stay in sync with the catalog in patcher.gd.
enum ModuleType {
	MOD_NOTE = 0,   // out: pitch(Hz), gate, velocity
	MOD_OSC = 1,    // in: pitch(Hz), fm ; out: audio
	MOD_NOISE = 2,  // out: audio
	MOD_FILTER = 3, // in: audio, cutoff-mod ; out: audio
	MOD_ADSR = 4,   // in: gate ; out: env(0..1)
	MOD_LFO = 5,    // out: lfo(-1..1)
	MOD_VCA = 6,    // in: audio, cv ; out: audio
	MOD_MIXER = 7,  // in: a,b,c,d ; out: audio
	MOD_OUTPUT = 8, // in: audio
	// Control modules (singletons; NOT instantiated in the per-voice graph).
	MOD_KEYBOARD = 9,  // out: MIDI
	MOD_SEQUENCER = 10, // out: MIDI
	MOD_VOICES = 11,    // in: MIDI ; out: pitch, gate, vel (the voice boundary)
	MOD_MIDI_TRANSPOSE = 12, // in: MIDI ; out: MIDI ; param[0] = semitones
	MOD_TYPE_COUNT = 13
};

// Global (post-mix) parameter ids. MUST stay in sync with patcher.gd.
enum GlobalId {
	G_MASTER_GAIN = 0,
	G_DELAY_TIME = 1,
	G_DELAY_FEEDBACK = 2,
	G_DELAY_MIX = 3,
	G_REVERB_ROOM = 4,
	G_REVERB_DAMP = 5,
	G_REVERB_WIDTH = 6,
	G_REVERB_MIX = 7,
	G_COUNT = 8
};

static const int MAX_PARAMS = 8;

// Per-voice note state, passed to every module each block (only NoteSource uses it).
struct VoiceContext {
	double sr = 48000.0;
	float pitch_hz = 440.0f;
	float gate = 0.0f;
	float velocity = 1.0f;
};

// Base class for every node in the patch graph. The graph owns the input
// buffers (it sums connected outputs into them); the module owns its outputs.
class GraphModule {
public:
	virtual ~GraphModule() = default;

	void init_ports(int nin, int nout, int max_block) {
		nin_ = nin;
		nout_ = nout;
		in_.assign(nin, std::vector<float>(max_block, 0.0f));
		out_.assign(nout, std::vector<float>(max_block, 0.0f));
	}

	virtual void prepare(double sr) { (void)sr; }
	virtual void reset() {}
	virtual void process(int n, const VoiceContext &ctx) = 0;

	// Value used to fill an input port that has no connections.
	virtual float input_default(int /*port*/) const { return 0.0f; }

	void set_params(const float *p) { params_ = p; }
	int nin() const { return nin_; }
	int nout() const { return nout_; }

	std::vector<std::vector<float>> in_;
	std::vector<std::vector<float>> out_;

protected:
	const float *params_ = nullptr;
	int nin_ = 0;
	int nout_ = 0;
};

} // namespace synth

#endif // SYNTH_GRAPH_MODULE_H
