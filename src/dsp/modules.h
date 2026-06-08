#ifndef SYNTH_MODULES_H
#define SYNTH_MODULES_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "adsr.h"
#include "delay.h"
#include "filter.h"
#include "graph_module.h"
#include "lfo.h"
#include "noise.h"
#include "oscillator.h"
#include "pluck.h"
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
	void prepare(double sr) override {
		osc_.set_sample_rate(sr);
		for (int k = 0; k < kUni; ++k) {
			uni_[k].set_sample_rate(sr);
		}
	}
	void reset() override {
		osc_.reset();
		for (int k = 0; k < kUni; ++k) {
			uni_[k].reset();
		}
	}

	void process(int n, const VoiceContext &) override {
		const int wave = static_cast<int>(params_[0]);
		const float pw = params_[3];
		const float detune = params_[4]; // 0 = single osc; >0 = supersaw unison
		osc_.set_waveform(wave);
		osc_.set_pulse_width(pw);
		const float tune = params_[1];
		const float fm_amt = params_[2];
		const float *pitch = in_[0].data();
		const float *fm = in_[1].data();
		const float semis = std::exp2(tune / 12.0f);

		if (detune <= 0.001f) {
			for (int i = 0; i < n; ++i) {
				float f = pitch[i] * semis + fm[i] * fm_amt;
				if (f < 0.0f) {
					f = 0.0f;
				}
				osc_.reset_frequency(f);
				out_[0][i] = osc_.process();
			}
			return;
		}

		// Supersaw: the main oscillator plus kUni detuned copies, summed.
		static const float kSpread[kUni] = { -0.4f, -0.25f, -0.11f, 0.11f, 0.25f, 0.4f };
		float mult[kUni];
		for (int k = 0; k < kUni; ++k) {
			uni_[k].set_waveform(wave);
			uni_[k].set_pulse_width(pw);
			mult[k] = std::exp2(kSpread[k] * detune / 12.0f);
		}
		for (int i = 0; i < n; ++i) {
			float f = pitch[i] * semis + fm[i] * fm_amt;
			if (f < 0.0f) {
				f = 0.0f;
			}
			osc_.reset_frequency(f);
			float sum = osc_.process();
			for (int k = 0; k < kUni; ++k) {
				uni_[k].reset_frequency(f * mult[k]);
				sum += uni_[k].process();
			}
			out_[0][i] = sum * 0.42f; // ~1/sqrt(7) keeps the level sane
		}
	}

	float input_default(int port) const override { return port == 0 ? 440.0f : 0.0f; }

private:
	static const int kUni = 6;
	Oscillator osc_;
	Oscillator uni_[kUni];
};

// --- Noise -------------------------------------------------------------------
class NoiseModule : public GraphModule {
public:
	void prepare(double) override {
		static uint32_t counter = 0;
		noise_.seed(0x9E3779B9u * (++counter));
	}
	void process(int n, const VoiceContext &) override {
		const int color = static_cast<int>(params_[0]); // 0 white, 1 pink, 2 brown
		for (int i = 0; i < n; ++i) {
			out_[0][i] = noise_.process_color(color);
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
		const int mode = static_cast<int>(params_[3]); // 0 LP, 1 HP, 2 BP, 3 notch
		const float *audio = in_[0].data();
		const float *cmod = in_[1].data();
		for (int i = 0; i < n; ++i) {
			const float c = cutoff * std::exp2(mod_amt * cmod[i]);
			out_[0][i] = filter_.process(audio[i], c, res, mode);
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

// --- MasterIn: emits the summed voice mix, stereo (out 0 = L, out 1 = R) ------
class MasterInModule : public GraphModule {
public:
	void process(int n, const VoiceContext &ctx) override {
		const float *l = ctx.master_in;
		const float *r = ctx.master_in_r ? ctx.master_in_r : ctx.master_in;
		for (int i = 0; i < n; ++i) {
			out_[0][i] = l ? l[i] : 0.0f;
			out_[1][i] = r ? r[i] : 0.0f;
		}
	}
};

// --- MasterOut: graph reads in_[0]/in_[1] as the final stereo output ----------
// Two inputs (L, R). A patch that only wires in_[0] plays mono (the playback
// mirrors L to R when no right channel is connected).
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

// --- Delay: stereo ping-pong with damped feedback. params [time, feedback, mix]
// Mono in -> stereo out (out_[0]=L, out_[1]=R).
class DelayModule : public GraphModule {
public:
	void prepare(double sr) override { delay_.prepare(sr, 2.0f); }
	void process(int n, const VoiceContext &) override {
		delay_.set_time(params_[0]);
		delay_.set_feedback(params_[1]);
		delay_.set_mix(params_[2]);
		// Mono-sum the stereo input to feed the ping-pong line.
		const float *l = in_[0].data();
		const float *r = in_[1].data();
		for (int i = 0; i < n; ++i) {
			mono_[i] = (l[i] + r[i]) * 0.5f;
		}
		delay_.process_block(mono_, out_[0].data(), out_[1].data(), n);
	}

private:
	StereoDelay delay_;
	float mono_[1024] = { 0.0f };
};

// --- Reverb: Freeverb fed mono -> stereo out (out_[0]=L, out_[1]=R).
// params [room, damp, mix]
class ReverbModule : public GraphModule {
public:
	void prepare(double sr) override { rv_.prepare(sr); }
	void process(int n, const VoiceContext &) override {
		rv_.set_room(params_[0]);
		rv_.set_damp(params_[1]);
		rv_.set_width(1.0f);
		rv_.set_mix(params_[2]);
		const float *inL = in_[0].data();
		const float *inR = in_[1].data();
		float *L = out_[0].data();
		float *R = out_[1].data();
		for (int i = 0; i < n; ++i) {
			L[i] = inL[i];
			R[i] = inR[i];
		}
		rv_.process_block(L, R, n); // wet/dry mix happens in-place, stereo
	}

private:
	Freeverb rv_;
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

// --- Bitcrusher: bit-depth + sample-rate reduction. params [bits, downsample, mix]
class BitcrusherModule : public GraphModule {
public:
	void reset() override {
		hold_ = 0.0f;
		counter_ = 0;
	}
	void process(int n, const VoiceContext &) override {
		float bits = params_[0];
		bits = bits < 1.0f ? 1.0f : (bits > 16.0f ? 16.0f : bits);
		int ds = static_cast<int>(params_[1]);
		if (ds < 1) {
			ds = 1;
		}
		const float mix = params_[2];
		const float half_levels = 0.5f * std::exp2(bits); // 2^bits quantisation steps
		const float *in = in_[0].data();
		for (int i = 0; i < n; ++i) {
			if (counter_ <= 0) {
				hold_ = std::floor(in[i] * half_levels + 0.5f) / half_levels;
				counter_ = ds;
			}
			--counter_;
			out_[0][i] = in[i] * (1.0f - mix) + hold_ * mix;
		}
	}

private:
	float hold_ = 0.0f;
	int counter_ = 0;
};

// --- Drive: tanh waveshaper / overdrive. params [drive, mix]
class DriveModule : public GraphModule {
public:
	void process(int n, const VoiceContext &) override {
		float drive = params_[0];
		if (drive < 1.0f) {
			drive = 1.0f;
		}
		const float mix = params_[1];
		const float norm = 1.0f / std::tanh(drive); // keep level roughly constant
		const float *in = in_[0].data();
		for (int i = 0; i < n; ++i) {
			const float d = std::tanh(in[i] * drive) * norm;
			out_[0][i] = in[i] * (1.0f - mix) + d * mix;
		}
	}
};

// --- RingMod: multiply two inputs (a * b). params [mix] ; in [a, b]
class RingModModule : public GraphModule {
public:
	void process(int n, const VoiceContext &) override {
		const float mix = params_[0];
		const float *a = in_[0].data();
		const float *b = in_[1].data();
		for (int i = 0; i < n; ++i) {
			out_[0][i] = a[i] * (1.0f - mix) + (a[i] * b[i]) * mix;
		}
	}
	float input_default(int port) const override { return port == 1 ? 1.0f : 0.0f; } // b unconnected = passthrough
};

// --- SampleHold: stepped random CV at [rate] Hz. out [-1..1]
class SampleHoldModule : public GraphModule {
public:
	void prepare(double sr) override {
		sr_ = sr;
		rng_.seed(0x2A1B3C4Du);
		phase_ = 1.0;
		val_ = 0.0f;
	}
	void reset() override { phase_ = 1.0; }
	void process(int n, const VoiceContext &) override {
		float rate = params_[0];
		if (rate < 0.01f) {
			rate = 0.01f;
		}
		const double inc = rate / sr_;
		for (int i = 0; i < n; ++i) {
			phase_ += inc;
			if (phase_ >= 1.0) {
				phase_ -= 1.0;
				val_ = rng_.process();
			}
			out_[0][i] = val_;
		}
	}

private:
	double sr_ = 48000.0;
	double phase_ = 1.0;
	float val_ = 0.0f;
	Noise rng_;
};

// --- Pluck: Karplus-Strong string. params [damping] ; in [pitch, gate]
class PluckModule : public GraphModule {
public:
	void prepare(double sr) override {
		ks_.prepare(sr);
		prev_gate_ = 0.0f;
	}
	void reset() override { prev_gate_ = 0.0f; }
	void process(int n, const VoiceContext &) override {
		ks_.set_damping(params_[0]);
		const float *pitch = in_[0].data();
		const float *gate = in_[1].data();
		for (int i = 0; i < n; ++i) {
			if (gate[i] > 0.5f && prev_gate_ <= 0.5f) {
				ks_.pluck(pitch[i]);
			}
			prev_gate_ = gate[i];
			out_[0][i] = ks_.process();
		}
	}
	float input_default(int port) const override { return port == 0 ? 220.0f : 0.0f; }

private:
	KarplusStrong ks_;
	float prev_gate_ = 0.0f;
};

// --- Input: a smoothed value driven from gameplay script. params [value, smooth]
// Set [value] from GDScript (e.g. health, speed) and patch the output as CV.
class InputModule : public GraphModule {
public:
	void process(int n, const VoiceContext &) override {
		const float target = params_[0];
		float smooth = params_[1];
		smooth = smooth < 0.0f ? 0.0f : (smooth > 0.999f ? 0.999f : smooth);
		const float a = smooth * 0.9995f; // 0 = instant, ~1 = very slow glide
		for (int i = 0; i < n; ++i) {
			cur_ = flush_denorm(target + (cur_ - target) * a);
			out_[0][i] = cur_;
		}
	}

private:
	float cur_ = 0.0f;
};

// --- Drum: synthesized percussion, triggered by gate. params [type, tune, decay]
// type 0 kick, 1 snare, 2 hat, 3 tom. in [pitch, gate] ; out [audio].
class DrumModule : public GraphModule {
public:
	void prepare(double sr) override {
		sr_ = sr;
		rng_.seed(0x9933CE41u);
		reset();
	}
	void reset() override {
		amp_ = 0.0f;
		penv_ = 0.0f;
		phase_ = 0.0;
		prev_gate_ = 0.0f;
		hp_ = 0.0f;
		prevn_ = 0.0f;
		basef_ = 100.0f;
	}
	void process(int n, const VoiceContext &) override {
		const int type = static_cast<int>(params_[0]);
		const float tmul = std::exp2(params_[1] / 12.0f);
		float decay = params_[2];
		if (decay < 0.05f) {
			decay = 0.05f;
		}
		const float *pitch = in_[0].data();
		const float *gate = in_[1].data();
		const float dtime = decay * (type == 2 ? 0.06f : (type == 1 ? 0.18f : 0.35f));
		const float adec = std::exp(-1.0f / (dtime * static_cast<float>(sr_)));
		const float pdec = std::exp(-1.0f / (0.03f * static_cast<float>(sr_)));
		for (int i = 0; i < n; ++i) {
			if (gate[i] > 0.5f && prev_gate_ <= 0.5f) {
				amp_ = 1.0f;
				penv_ = 1.0f;
				phase_ = 0.0;
				float p = pitch[i];
				if (p < 20.0f) {
					p = (type == 0 ? 55.0f : (type == 3 ? 90.0f : 220.0f));
				}
				basef_ = p * tmul;
			}
			prev_gate_ = gate[i];
			float out = 0.0f;
			switch (type) {
				case 1: { // snare: noise + a short mid tone
					phase_ += basef_ * 1.8f / sr_;
					if (phase_ >= 1.0) {
						phase_ -= 1.0;
					}
					const float tone = std::sin(static_cast<float>(phase_) * kTwoPiF);
					out = (rng_.process() * 0.8f + tone * 0.4f) * amp_;
				} break;
				case 2: { // hat: high-passed noise
					const float w = rng_.process();
					hp_ = 0.92f * (hp_ + w - prevn_);
					prevn_ = w;
					out = hp_ * amp_;
				} break;
				default: { // kick (0) / tom (3): pitched sine with a downward sweep
					const float f = basef_ * (1.0f + penv_ * (type == 0 ? 4.0f : 2.0f));
					penv_ *= pdec;
					phase_ += f / sr_;
					if (phase_ >= 1.0) {
						phase_ -= 1.0;
					}
					out = std::sin(static_cast<float>(phase_) * kTwoPiF) * amp_;
				} break;
			}
			amp_ *= adec;
			out_[0][i] = out;
		}
	}
	float input_default(int port) const override { return port == 0 ? 110.0f : 0.0f; }

private:
	static constexpr float kTwoPiF = 6.2831853f;
	double sr_ = 48000.0;
	double phase_ = 0.0;
	float amp_ = 0.0f;
	float penv_ = 0.0f;
	float hp_ = 0.0f;
	float prevn_ = 0.0f;
	float basef_ = 100.0f;
	float prev_gate_ = 0.0f;
	Noise rng_;
};

// --- Chorus / Flanger: LFO-modulated short delay mixed with the dry signal.
// params [rate (Hz), depth (0..1), mix]
class ChorusModule : public GraphModule {
public:
	void prepare(double sr) override {
		sr_ = sr;
		buf_.assign(static_cast<int>(sr * 0.05) + 4, 0.0f); // up to 50 ms
		wpos_ = 0;
		phase_ = 0.0;
	}
	void reset() override {
		std::fill(buf_.begin(), buf_.end(), 0.0f);
		wpos_ = 0;
		phase_ = 0.0;
	}
	void process(int n, const VoiceContext &) override {
		float rate = params_[0];
		if (rate < 0.01f) {
			rate = 0.01f;
		}
		float depth = params_[1];
		depth = depth < 0.0f ? 0.0f : (depth > 1.0f ? 1.0f : depth);
		const float mix = params_[2];
		const int size = static_cast<int>(buf_.size());
		const double inc = rate / sr_;
		const float base = 0.012f * static_cast<float>(sr_); // 12 ms base delay
		const float sweep = 0.010f * static_cast<float>(sr_); // +/- 10 ms
		const float *in = in_[0].data();
		for (int i = 0; i < n; ++i) {
			phase_ += inc;
			if (phase_ >= 1.0) {
				phase_ -= 1.0;
			}
			const float lfo = 0.5f - 0.5f * std::cos(static_cast<float>(phase_) * 6.2831853f);
			float rp = static_cast<float>(wpos_) - (base + sweep * depth * lfo);
			while (rp < 0.0f) {
				rp += size;
			}
			const int r0 = static_cast<int>(rp);
			const float frac = rp - static_cast<float>(r0);
			int r1 = r0 + 1;
			if (r1 >= size) {
				r1 -= size;
			}
			const float wet = buf_[r0] * (1.0f - frac) + buf_[r1] * frac;
			buf_[wpos_] = in[i];
			if (++wpos_ >= size) {
				wpos_ = 0;
			}
			out_[0][i] = in[i] * (1.0f - mix) + wet * mix;
		}
	}

private:
	double sr_ = 48000.0;
	std::vector<float> buf_;
	int wpos_ = 0;
	double phase_ = 0.0;
};

// --- Pan: equal-power stereo placement. param [pan] ; in [audio, pan] ; out [L, R]
// Effective pan = param + pan-CV input, clamped to [-1, 1] (-1 left .. +1 right).
class PanModule : public GraphModule {
public:
	void process(int n, const VoiceContext &) override {
		const float pbase = params_[0];
		const float *in = in_[0].data();
		const float *pcv = in_[1].data();
		float *L = out_[0].data();
		float *R = out_[1].data();
		for (int i = 0; i < n; ++i) {
			float p = pbase + pcv[i];
			p = p < -1.0f ? -1.0f : (p > 1.0f ? 1.0f : p);
			const float a = (p + 1.0f) * 0.7853981634f; // 0 .. PI/2
			L[i] = in[i] * std::cos(a);
			R[i] = in[i] * std::sin(a);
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
		case MOD_OUTPUT: m = new OutputModule(); nin = 2; nout = 0; break;
		case MOD_VOICES: m = new VoicesModule(); nin = 1; nout = 3; break;
		case MOD_MASTER_IN: m = new MasterInModule(); nin = 0; nout = 2; break;
		case MOD_DELAY: m = new DelayModule(); nin = 2; nout = 2; break;
		case MOD_REVERB: m = new ReverbModule(); nin = 2; nout = 2; break;
		case MOD_MASTER_OUT: m = new MasterOutModule(); nin = 2; nout = 0; break;
		case MOD_SCOPE: m = new ScopeModule(); nin = 1; nout = 1; break;
		case MOD_BITCRUSHER: m = new BitcrusherModule(); nin = 1; nout = 1; break;
		case MOD_DRIVE: m = new DriveModule(); nin = 1; nout = 1; break;
		case MOD_RINGMOD: m = new RingModModule(); nin = 2; nout = 1; break;
		case MOD_SAMPLEHOLD: m = new SampleHoldModule(); nin = 0; nout = 1; break;
		case MOD_PLUCK: m = new PluckModule(); nin = 2; nout = 1; break;
		case MOD_INPUT: m = new InputModule(); nin = 0; nout = 1; break;
		case MOD_DRUM: m = new DrumModule(); nin = 2; nout = 1; break;
		case MOD_CHORUS: m = new ChorusModule(); nin = 1; nout = 1; break;
		case MOD_PAN: m = new PanModule(); nin = 2; nout = 2; break;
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
