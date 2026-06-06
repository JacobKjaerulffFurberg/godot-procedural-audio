#ifndef SYNTH_MODULES_H
#define SYNTH_MODULES_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "adsr.h"
#include "filter.h"
#include "graph_module.h"
#include "lfo.h"
#include "noise.h"
#include "oscillator.h"
#include "reverb.h"

namespace synth {

// --- NoteSource: emits the voice's pitch/gate/velocity -----------------------
class NoteModule : public GraphModule {
public:
	void process(int n, const VoiceContext &ctx) override {
		for (int i = 0; i < n; ++i) {
			out_[0][i] = ctx.pitch_hz;
			out_[1][i] = ctx.gate;
			out_[2][i] = ctx.velocity;
		}
	}
};

// --- Oscillator: params [wave, tune(semi), fm_amt] ---------------------------
class OscModule : public GraphModule {
public:
	void prepare(double sr) override { osc_.set_sample_rate(sr); }
	void reset() override { osc_.reset(); }

	void process(int n, const VoiceContext &) override {
		osc_.set_waveform(static_cast<int>(params_[0]));
		const float tune = params_[1];
		const float fm_amt = params_[2];
		const float *pitch = in_[0].data();
		const float *fm = in_[1].data();
		const float semis = std::exp2(tune / 12.0f);
		for (int i = 0; i < n; ++i) {
			float f = pitch[i] * semis + fm[i] * fm_amt;
			if (f < 0.0f) {
				f = 0.0f;
			}
			osc_.reset_frequency(f);
			out_[0][i] = osc_.process();
		}
	}

	float input_default(int port) const override { return port == 0 ? 440.0f : 0.0f; }

private:
	Oscillator osc_;
};

// --- Noise -------------------------------------------------------------------
class NoiseModule : public GraphModule {
public:
	void prepare(double) override {
		static uint32_t counter = 0;
		noise_.seed(0x9E3779B9u * (++counter));
	}
	void process(int n, const VoiceContext &) override {
		for (int i = 0; i < n; ++i) {
			out_[0][i] = noise_.process();
		}
	}

private:
	Noise noise_;
};

// --- Filter (SVF LP): params [cutoff(Hz), res, mod_amt(oct)] ------------------
class FilterModule : public GraphModule {
public:
	void prepare(double sr) override { filter_.set_sample_rate(sr); }
	void reset() override { filter_.reset(); }

	void process(int n, const VoiceContext &) override {
		const float cutoff = params_[0];
		const float res = params_[1];
		const float mod_amt = params_[2];
		const float *audio = in_[0].data();
		const float *cmod = in_[1].data();
		for (int i = 0; i < n; ++i) {
			const float c = cutoff * std::exp2(mod_amt * cmod[i]);
			out_[0][i] = filter_.process_lp(audio[i], c, res);
		}
	}

private:
	SVF filter_;
};

// --- ADSR: params [a, d, s, r] -----------------------------------------------
class ADSRModule : public GraphModule {
public:
	void prepare(double sr) override { env_.set_sample_rate(sr); }
	void reset() override {
		prev_gate_ = 0.0f;
		env_.gate(false);
	}

	void process(int n, const VoiceContext &) override {
		env_.set_delay(params_[0]);
		env_.set_attack(params_[1]);
		env_.set_hold(params_[2]);
		env_.set_decay(params_[3]);
		env_.set_sustain(params_[4]);
		env_.set_release(params_[5]);
		const float *g = in_[0].data();
		for (int i = 0; i < n; ++i) {
			const float gate = g[i];
			if (gate > 0.5f && prev_gate_ <= 0.5f) {
				env_.gate(true);
			} else if (gate <= 0.5f && prev_gate_ > 0.5f) {
				env_.gate(false);
			}
			prev_gate_ = gate;
			out_[0][i] = env_.process();
		}
	}

private:
	ADSR env_;
	float prev_gate_ = 0.0f;
};

// --- LFO: params [rate(Hz), wave] --------------------------------------------
class LFOModule : public GraphModule {
public:
	void prepare(double sr) override { lfo_.set_sample_rate(sr); }
	void reset() override { lfo_.retrigger(); }

	void process(int n, const VoiceContext &) override {
		lfo_.set_rate(params_[0]);
		lfo_.set_waveform(static_cast<int>(params_[1]));
		for (int i = 0; i < n; ++i) {
			out_[0][i] = lfo_.process();
		}
	}

private:
	LFO lfo_;
};

// --- VCA: params [gain] ; in [audio, cv(default 1)] --------------------------
class VCAModule : public GraphModule {
public:
	void process(int n, const VoiceContext &) override {
		const float gain = params_[0];
		const float *a = in_[0].data();
		const float *cv = in_[1].data();
		for (int i = 0; i < n; ++i) {
			out_[0][i] = a[i] * cv[i] * gain;
		}
	}
	float input_default(int port) const override { return port == 1 ? 1.0f : 0.0f; }
};

// --- Mixer: params [l0, l1, l2, l3] ------------------------------------------
class MixerModule : public GraphModule {
public:
	void process(int n, const VoiceContext &) override {
		const float l0 = params_[0];
		const float l1 = params_[1];
		const float l2 = params_[2];
		const float l3 = params_[3];
		const float *a = in_[0].data();
		const float *b = in_[1].data();
		const float *c = in_[2].data();
		const float *d = in_[3].data();
		for (int i = 0; i < n; ++i) {
			out_[0][i] = a[i] * l0 + b[i] * l1 + c[i] * l2 + d[i] * l3;
		}
	}
};

// --- Output: graph reads in_[0] as the voice result --------------------------
class OutputModule : public GraphModule {
public:
	void process(int, const VoiceContext &) override {}
};

// --- MasterIn: emits the summed voice mix (master graph only) -----------------
class MasterInModule : public GraphModule {
public:
	void process(int n, const VoiceContext &ctx) override {
		if (ctx.master_in) {
			for (int i = 0; i < n; ++i) {
				out_[0][i] = ctx.master_in[i];
			}
		} else {
			for (int i = 0; i < n; ++i) {
				out_[0][i] = 0.0f;
			}
		}
	}
};

// --- MasterOut: graph reads in_[0] as the final output ------------------------
class MasterOutModule : public GraphModule {
public:
	void process(int, const VoiceContext &) override {}
};

// --- Scope: passes audio through and captures it for the UI oscilloscope -------
class ScopeModule : public GraphModule {
public:
	void process(int n, const VoiceContext &ctx) override {
		const float *in = in_[0].data();
		for (int i = 0; i < n; ++i) {
			out_[0][i] = in[i];
		}
		if (ctx.scope) {
			uint32_t w = ctx.scope->write.load(std::memory_order_relaxed);
			for (int i = 0; i < n; ++i) {
				ctx.scope->buf[(w + i) & (ScopeRing::SIZE - 1)] = in[i];
			}
			ctx.scope->write.store(w + static_cast<uint32_t>(n), std::memory_order_relaxed);
		}
	}
};

// --- Delay: mono delay line with damped feedback. params [time, feedback, mix] -
class DelayModule : public GraphModule {
public:
	void prepare(double sr) override {
		sr_ = sr;
		int max = static_cast<int>(sr * 2.0) + 4;
		buf_.assign(max, 0.0f);
		wpos_ = 0;
		damp_ = 0.0f;
	}
	void reset() override {
		std::fill(buf_.begin(), buf_.end(), 0.0f);
		damp_ = 0.0f;
		wpos_ = 0;
	}
	void process(int n, const VoiceContext &) override {
		const float mix = params_[2];
		const float fb = params_[1];
		const int size = static_cast<int>(buf_.size());
		int d = static_cast<int>(params_[0] * sr_);
		if (d < 1) {
			d = 1;
		} else if (d >= size) {
			d = size - 1;
		}
		const float a = 1.0f - 0.27f; // fixed high-freq damping in feedback
		const float *in = in_[0].data();
		for (int i = 0; i < n; ++i) {
			int r = wpos_ - d;
			if (r < 0) {
				r += size;
			}
			const float dl = buf_[r];
			damp_ += (dl - damp_) * a;
			buf_[wpos_] = in[i] + damp_ * fb;
			out_[0][i] = in[i] * (1.0f - mix) + dl * mix;
			if (++wpos_ >= size) {
				wpos_ = 0;
			}
		}
	}

private:
	double sr_ = 48000.0;
	std::vector<float> buf_;
	int wpos_ = 0;
	float damp_ = 0.0f;
};

// --- Reverb: Freeverb fed mono, summed back to mono. params [room, damp, mix] --
class ReverbModule : public GraphModule {
public:
	void prepare(double sr) override {
		rv_.prepare(sr);
		l_.assign(2048, 0.0f);
		r_.assign(2048, 0.0f);
	}
	void process(int n, const VoiceContext &) override {
		rv_.set_room(params_[0]);
		rv_.set_damp(params_[1]);
		rv_.set_width(1.0f);
		rv_.set_mix(params_[2]);
		const float *in = in_[0].data();
		for (int i = 0; i < n; ++i) {
			l_[i] = in[i];
			r_[i] = in[i];
		}
		rv_.process_block(l_.data(), r_.data(), n);
		for (int i = 0; i < n; ++i) {
			out_[0][i] = (l_[i] + r_[i]) * 0.5f;
		}
	}

private:
	Freeverb rv_;
	std::vector<float> l_;
	std::vector<float> r_;
};

// --- Voices: the voice boundary. Has a MIDI input (used only by the engine's
// routing scan, ignored here) and emits this voice's pitch/gate/velocity. ------
class VoicesModule : public GraphModule {
public:
	void process(int n, const VoiceContext &ctx) override {
		for (int i = 0; i < n; ++i) {
			out_[0][i] = ctx.pitch_hz;
			out_[1][i] = ctx.gate;
			out_[2][i] = ctx.velocity;
		}
	}
};

// Factory. Allocates (used during graph (re)build, off the realtime hot loop).
inline GraphModule *make_module(int type, int max_block) {
	GraphModule *m = nullptr;
	int nin = 0;
	int nout = 0;
	switch (type) {
		case MOD_NOTE: m = new NoteModule(); nin = 0; nout = 3; break;
		case MOD_OSC: m = new OscModule(); nin = 2; nout = 1; break;
		case MOD_NOISE: m = new NoiseModule(); nin = 0; nout = 1; break;
		case MOD_FILTER: m = new FilterModule(); nin = 2; nout = 1; break;
		case MOD_ADSR: m = new ADSRModule(); nin = 1; nout = 1; break;
		case MOD_LFO: m = new LFOModule(); nin = 0; nout = 1; break;
		case MOD_VCA: m = new VCAModule(); nin = 2; nout = 1; break;
		case MOD_MIXER: m = new MixerModule(); nin = 4; nout = 1; break;
		case MOD_OUTPUT: m = new OutputModule(); nin = 1; nout = 0; break;
		case MOD_VOICES: m = new VoicesModule(); nin = 1; nout = 3; break;
		case MOD_MASTER_IN: m = new MasterInModule(); nin = 0; nout = 1; break;
		case MOD_DELAY: m = new DelayModule(); nin = 1; nout = 1; break;
		case MOD_REVERB: m = new ReverbModule(); nin = 1; nout = 1; break;
		case MOD_MASTER_OUT: m = new MasterOutModule(); nin = 1; nout = 0; break;
		case MOD_SCOPE: m = new ScopeModule(); nin = 1; nout = 1; break;
		// Control/MIDI modules are singletons handled by the engine, not the voice graph.
		case MOD_KEYBOARD: return nullptr;
		case MOD_SEQUENCER: return nullptr;
		case MOD_MIDI_TRANSPOSE: return nullptr;
		case MOD_MIDI_ARP: return nullptr;
		default: return nullptr;
	}
	m->init_ports(nin, nout, max_block);
	return m;
}

} // namespace synth

#endif // SYNTH_MODULES_H
