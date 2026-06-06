#ifndef SYNTH_PARAMS_H
#define SYNTH_PARAMS_H

namespace synth {

// Global synth parameters, shared by all voices. Audio-thread owned; updated by
// SET_PARAM commands. Stored as a flat float array indexed by ParamId so the
// command handler is a one-liner. NOTE: keep this enum in sync with the mirror
// in keyboard.gd.
enum ParamId {
	P_MASTER_GAIN = 0,
	P_OSC_WAVEFORM = 1, // 0 sine, 1 saw, 2 square
	P_OSC_LEVEL = 2,
	P_NOISE_LEVEL = 3,
	P_FILTER_CUTOFF = 4, // Hz
	P_FILTER_RES = 5,    // 0..1
	P_FILTER_ENV_AMT = 6, // octaves of cutoff added by mod-env
	P_AMP_ATTACK = 7,
	P_AMP_DECAY = 8,
	P_AMP_SUSTAIN = 9,
	P_AMP_RELEASE = 10,
	P_MOD_ATTACK = 11,
	P_MOD_DECAY = 12,
	P_MOD_SUSTAIN = 13,
	P_MOD_RELEASE = 14,
	P_LFO_WAVEFORM = 15,
	P_LFO_RATE = 16,      // Hz
	P_LFO_PITCH_AMT = 17, // semitones of vibrato
	P_LFO_CUTOFF_AMT = 18, // octaves of cutoff wobble
	// Global FX (post-mix)
	P_DELAY_TIME = 19,     // seconds
	P_DELAY_FEEDBACK = 20, // 0..~0.95
	P_DELAY_MIX = 21,      // 0..1
	P_REVERB_ROOM = 22,    // 0..1
	P_REVERB_DAMP = 23,    // 0..1
	P_REVERB_WIDTH = 24,   // 0..1
	P_REVERB_MIX = 25,     // 0..1
	P_COUNT = 26
};

struct SynthParams {
	float v[P_COUNT];

	void set_defaults() {
		v[P_MASTER_GAIN] = 0.25f;
		v[P_OSC_WAVEFORM] = 1.0f;
		v[P_OSC_LEVEL] = 0.8f;
		v[P_NOISE_LEVEL] = 0.0f;
		v[P_FILTER_CUTOFF] = 2200.0f;
		v[P_FILTER_RES] = 0.25f;
		v[P_FILTER_ENV_AMT] = 2.5f;
		v[P_AMP_ATTACK] = 0.005f;
		v[P_AMP_DECAY] = 0.15f;
		v[P_AMP_SUSTAIN] = 0.75f;
		v[P_AMP_RELEASE] = 0.30f;
		v[P_MOD_ATTACK] = 0.005f;
		v[P_MOD_DECAY] = 0.25f;
		v[P_MOD_SUSTAIN] = 0.0f;
		v[P_MOD_RELEASE] = 0.25f;
		v[P_LFO_WAVEFORM] = 0.0f;
		v[P_LFO_RATE] = 5.0f;
		v[P_LFO_PITCH_AMT] = 0.0f;
		v[P_LFO_CUTOFF_AMT] = 0.0f;
		v[P_DELAY_TIME] = 0.33f;
		v[P_DELAY_FEEDBACK] = 0.40f;
		v[P_DELAY_MIX] = 0.0f; // off by default
		v[P_REVERB_ROOM] = 0.6f;
		v[P_REVERB_DAMP] = 0.5f;
		v[P_REVERB_WIDTH] = 1.0f;
		v[P_REVERB_MIX] = 0.18f; // subtle reverb on by default
	}
};

} // namespace synth

#endif // SYNTH_PARAMS_H
