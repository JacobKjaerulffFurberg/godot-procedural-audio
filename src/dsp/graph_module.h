#ifndef SYNTH_GRAPH_MODULE_H
#define SYNTH_GRAPH_MODULE_H

#include <atomic>
#include <vector>

namespace synth {

// Lock-free ring the oscilloscope writes into (audio thread) and GDScript reads
// (main thread) for display. Tearing is fine — it's just a visualization.
struct ScopeRing {
	static const int SIZE = 1024; // power of two
	float buf[SIZE];
	std::atomic<uint32_t> write{ 0 };
	ScopeRing() {
		for (int i = 0; i < SIZE; ++i) {
			buf[i] = 0.0f;
		}
	}
};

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
	MOD_MIDI_ARP = 13,       // in: MIDI ; out: MIDI ; arpeggiates held notes
	// Master-section modules (run once on the summed voices, not per-voice).
	MOD_MASTER_IN = 14,  // out: audio = the summed voice mix
	MOD_DELAY = 15,      // in: audio ; out: audio (time, feedback, mix)
	MOD_REVERB = 16,     // in: audio ; out: audio (room, damp, mix)
	MOD_MASTER_OUT = 17, // in: audio = the final output
	MOD_SCOPE = 18,      // in: audio ; out: audio (passthrough) ; captures for display
	// Voice-domain inserts / sources / modulators added 2026-06.
	MOD_BITCRUSHER = 19, // in: audio ; out: audio (bits, downsample, mix)
	MOD_DRIVE = 20,      // in: audio ; out: audio (drive, mix) — tanh waveshaper
	MOD_RINGMOD = 21,    // in: a, b ; out: audio (mix) — a * b
	MOD_SAMPLEHOLD = 22, // out: cv(-1..1) — stepped random at [rate] Hz
	MOD_PLUCK = 23,      // in: pitch, gate ; out: audio — Karplus-Strong string
	MOD_INPUT = 24,      // out: cv — a smoothed value driven from gameplay script
	MOD_DRUM = 25,       // in: pitch, gate ; out: audio — synthesized percussion
	MOD_CHORUS = 26,     // in: audio ; out: audio — modulated delay (chorus/flanger)
	MOD_PAN = 27,        // in: audio, pan ; out: L, R — equal-power stereo placement
	MOD_TYPE_COUNT = 28
};

// Insert FX that may live in EITHER the per-voice graph or the master graph
// (the engine routes by an explicit flag when added). is_master_type() stays the
// fixed master-only set; these are the "dual-domain" ones.
inline bool is_dual_domain_type(int t) {
	return t == MOD_BITCRUSHER || t == MOD_DRIVE || t == MOD_RINGMOD || t == MOD_CHORUS;
}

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
	G_BPM = 8, // global tempo shared by all sequencers & arpeggiators
	G_COUNT = 9
};

static const int MAX_PARAMS = 8;

// Parameter names per module type, in set_param index order. Used by the
// SynthModule handle API so scripts use names instead of indices. Returns the
// count and sets [param names].
inline int module_param_names(int type, const char *const *&names) {
	static const char *osc[] = { "wave", "tune", "fm_amt", "pw", "detune" };
	static const char *noise[] = { "color" };
	static const char *filter[] = { "cutoff", "res", "mod_oct", "mode" };
	static const char *adsr[] = { "delay", "attack", "hold", "decay", "sustain", "release" };
	static const char *lfo[] = { "rate", "wave" };
	static const char *vca[] = { "gain" };
	static const char *mixer[] = { "a", "b", "c", "d" };
	static const char *transpose[] = { "semitones" };
	static const char *arp[] = { "division", "mode", "octaves", "gate" };
	static const char *delay[] = { "time", "feedback", "mix" };
	static const char *reverb[] = { "room", "damp", "mix" };
	static const char *bitcrusher[] = { "bits", "downsample", "mix" };
	static const char *drive[] = { "drive", "mix" };
	static const char *ringmod[] = { "mix" };
	static const char *samplehold[] = { "rate" };
	static const char *pluck[] = { "damping" };
	static const char *input[] = { "value", "smooth" };
	static const char *drum[] = { "type", "tune", "decay" };
	static const char *chorus[] = { "rate", "depth", "mix" };
	static const char *pan[] = { "pan" };
	switch (type) {
		case MOD_MIDI_ARP: names = arp; return 4;
		case MOD_DELAY: names = delay; return 3;
		case MOD_REVERB: names = reverb; return 3;
		case MOD_OSC: names = osc; return 5;
		case MOD_NOISE: names = noise; return 1;
		case MOD_FILTER: names = filter; return 4;
		case MOD_ADSR: names = adsr; return 6;
		case MOD_LFO: names = lfo; return 2;
		case MOD_VCA: names = vca; return 1;
		case MOD_MIXER: names = mixer; return 4;
		case MOD_MIDI_TRANSPOSE: names = transpose; return 1;
		case MOD_BITCRUSHER: names = bitcrusher; return 3;
		case MOD_DRIVE: names = drive; return 2;
		case MOD_RINGMOD: names = ringmod; return 1;
		case MOD_SAMPLEHOLD: names = samplehold; return 1;
		case MOD_PLUCK: names = pluck; return 1;
		case MOD_INPUT: names = input; return 2;
		case MOD_DRUM: names = drum; return 3;
		case MOD_CHORUS: names = chorus; return 3;
		case MOD_PAN: names = pan; return 1;
		default: names = nullptr; return 0;
	}
}

// Port names per module type, in port-index order, for input and output ports.
// Lets the handle API connect modules by name ("pitch", "cv", ...) instead of
// raw indices. MUST stay in sync with make_module() port counts and the patcher
// CATALOG. Returns the count and sets [param names].
inline int module_port_names(int type, bool is_input, const char *const *&names) {
	static const char *pgv[] = { "pitch", "gate", "vel" }; // NoteSource / Voices outs
	static const char *audio[] = { "out" };
	static const char *midi[] = { "midi" };
	static const char *stereo[] = { "L", "R" };
	static const char *env[] = { "env" };
	static const char *osc_in[] = { "pitch", "fm" };
	static const char *filt_in[] = { "in", "cutoff" };
	static const char *gate_in[] = { "gate" };
	static const char *vca_in[] = { "in", "cv" };
	static const char *mix_in[] = { "a", "b", "c", "d" };
	static const char *in1[] = { "in" };
	static const char *ab_in[] = { "a", "b" };
	static const char *pluck_in[] = { "pitch", "gate" };
	static const char *pan_in[] = { "in", "pan" };
	if (is_input) {
		switch (type) {
			case MOD_OSC: names = osc_in; return 2;
			case MOD_FILTER: names = filt_in; return 2;
			case MOD_ADSR: names = gate_in; return 1;
			case MOD_VCA: names = vca_in; return 2;
			case MOD_MIXER: names = mix_in; return 4;
			case MOD_OUTPUT: names = stereo; return 2; // L, R
			case MOD_VOICES: names = midi; return 1;
			case MOD_MIDI_TRANSPOSE: names = midi; return 1;
			case MOD_MIDI_ARP: names = midi; return 1;
			case MOD_DELAY: names = stereo; return 2;
			case MOD_REVERB: names = stereo; return 2;
			case MOD_MASTER_OUT: names = stereo; return 2;
			case MOD_SCOPE: names = in1; return 1;
			case MOD_BITCRUSHER: names = in1; return 1;
			case MOD_DRIVE: names = in1; return 1;
			case MOD_RINGMOD: names = ab_in; return 2;
			case MOD_PLUCK: names = pluck_in; return 2;
			case MOD_DRUM: names = pluck_in; return 2;
			case MOD_CHORUS: names = in1; return 1;
			case MOD_PAN: names = pan_in; return 2;
			default: names = nullptr; return 0;
		}
	}
	switch (type) {
		case MOD_NOTE: names = pgv; return 3;
		case MOD_VOICES: names = pgv; return 3;
		case MOD_OSC: names = audio; return 1;
		case MOD_NOISE: names = audio; return 1;
		case MOD_FILTER: names = audio; return 1;
		case MOD_ADSR: names = env; return 1;
		case MOD_LFO: names = audio; return 1;
		case MOD_VCA: names = audio; return 1;
		case MOD_MIXER: names = audio; return 1;
		case MOD_KEYBOARD: names = midi; return 1;
		case MOD_SEQUENCER: names = midi; return 1;
		case MOD_MIDI_TRANSPOSE: names = midi; return 1;
		case MOD_MIDI_ARP: names = midi; return 1;
		case MOD_MASTER_IN: names = stereo; return 2;
		case MOD_DELAY: names = stereo; return 2;
		case MOD_REVERB: names = stereo; return 2;
		case MOD_SCOPE: names = audio; return 1;
		case MOD_BITCRUSHER: names = audio; return 1;
		case MOD_DRIVE: names = audio; return 1;
		case MOD_RINGMOD: names = audio; return 1;
		case MOD_SAMPLEHOLD: names = audio; return 1;
		case MOD_PLUCK: names = audio; return 1;
		case MOD_INPUT: names = audio; return 1;
		case MOD_DRUM: names = audio; return 1;
		case MOD_CHORUS: names = audio; return 1;
		case MOD_PAN: names = stereo; return 2;
		default: names = nullptr; return 0;
	}
}

// Per-voice note state, passed to every module each block (only NoteSource uses it).
struct VoiceContext {
	double sr = 48000.0;
	float pitch_hz = 440.0f;
	float gate = 0.0f;
	float velocity = 1.0f;
	const float *master_in = nullptr;   // summed voice mix, left  (master graph only)
	const float *master_in_r = nullptr; // summed voice mix, right (master graph only)
	ScopeRing *scope = nullptr;         // set on the master graph so a Scope can capture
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
