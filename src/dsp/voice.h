#ifndef SYNTH_VOICE_H
#define SYNTH_VOICE_H

#include <cmath>
#include <cstdint>

#include "adsr.h"
#include "filter.h"
#include "mixer.h"
#include "noise.h"
#include "oscillator.h"
#include "params.h"
#include "vca.h"

namespace synth {

inline float midi_to_freq(float midi) {
	return 440.0f * std::exp2((midi - 69.0f) / 12.0f);
}

// One polyphonic voice: osc + noise -> mixer -> filter -> VCA, with a dedicated
// amp envelope and a mod envelope (-> filter cutoff). The global LFO is passed
// in per sample. Audio-thread only.
class Voice {
public:
	void prepare(double sr, uint32_t noise_seed) {
		osc_.set_sample_rate(sr);
		amp_env_.set_sample_rate(sr);
		mod_env_.set_sample_rate(sr);
		filter_.set_sample_rate(sr);
		noise_.seed(noise_seed);
	}

	void note_on(int midi, float vel, const SynthParams &p) {
		midi_ = midi;
		vel_ = vel;
		active_ = true;
		releasing_ = false;
		osc_.set_waveform(static_cast<int>(p.v[P_OSC_WAVEFORM]));
		osc_.reset_frequency(midi_to_freq(static_cast<float>(midi)));
		filter_.reset();
		apply_env_params(p);
		amp_env_.gate(true);
		mod_env_.gate(true);
	}

	void note_off() {
		amp_env_.gate(false);
		mod_env_.gate(false);
		releasing_ = true;
	}

	bool active() const { return active_; }
	bool releasing() const { return releasing_; }
	int midi() const { return midi_; }

	// Add this voice's output into out[0..n). lfo_buf holds the global LFO value
	// per sample (bipolar). Master gain is applied later by the playback.
	void process_block(const SynthParams &p, const float *lfo_buf, float *out, int n) {
		if (!active_) {
			return;
		}
		apply_env_params(p);
		osc_.set_waveform(static_cast<int>(p.v[P_OSC_WAVEFORM]));

		const float base_freq = midi_to_freq(static_cast<float>(midi_));
		const float osc_level = p.v[P_OSC_LEVEL];
		const float noise_level = p.v[P_NOISE_LEVEL];
		const float base_cutoff = p.v[P_FILTER_CUTOFF];
		const float res = p.v[P_FILTER_RES];
		const float env_amt = p.v[P_FILTER_ENV_AMT];
		const float lfo_pitch = p.v[P_LFO_PITCH_AMT];
		const float lfo_cut = p.v[P_LFO_CUTOFF_AMT];

		for (int i = 0; i < n; ++i) {
			const float a = amp_env_.process();
			const float m = mod_env_.process();
			const float lfo = lfo_buf[i];

			// Pitch (+ vibrato in semitones).
			const float freq = base_freq * std::exp2((lfo_pitch * lfo) / 12.0f);
			osc_.reset_frequency(freq);

			// Source mix: oscillator + noise.
			const float mixed = Mixer::mix2(osc_.process(), osc_level, noise_.process(), noise_level);

			// Filter cutoff modulated by mod-env (octaves) and LFO (octaves).
			const float cutoff = base_cutoff * std::exp2(env_amt * m + lfo_cut * lfo);
			const float filtered = filter_.process_lp(mixed, cutoff, res);

			// VCA: amp envelope * velocity.
			out[i] += VCA::process(filtered, a * vel_);
		}

		if (amp_env_.idle()) {
			active_ = false;
			releasing_ = false;
		}
	}

private:
	void apply_env_params(const SynthParams &p) {
		amp_env_.set_attack(p.v[P_AMP_ATTACK]);
		amp_env_.set_decay(p.v[P_AMP_DECAY]);
		amp_env_.set_sustain(p.v[P_AMP_SUSTAIN]);
		amp_env_.set_release(p.v[P_AMP_RELEASE]);
		mod_env_.set_attack(p.v[P_MOD_ATTACK]);
		mod_env_.set_decay(p.v[P_MOD_DECAY]);
		mod_env_.set_sustain(p.v[P_MOD_SUSTAIN]);
		mod_env_.set_release(p.v[P_MOD_RELEASE]);
	}

	Oscillator osc_;
	Noise noise_;
	ADSR amp_env_;
	ADSR mod_env_;
	SVF filter_;

	int midi_ = 60;
	float vel_ = 1.0f;
	bool active_ = false;
	bool releasing_ = false;
};

} // namespace synth

#endif // SYNTH_VOICE_H
