#include "synth_playback.h"

#include <cmath>
#include <cstdint>

#include <godot_cpp/classes/audio_server.hpp>

using namespace godot;
using namespace synth;

static inline float midi_to_freq(int midi) {
	return 440.0f * std::exp2((static_cast<float>(midi) - 69.0f) / 12.0f);
}

SynthPlayback::SynthPlayback() {
	globals[G_MASTER_GAIN] = 0.25f;
	globals[G_DELAY_TIME] = 0.33f;
	globals[G_DELAY_FEEDBACK] = 0.40f;
	globals[G_DELAY_MIX] = 0.0f;
	globals[G_REVERB_ROOM] = 0.6f;
	globals[G_REVERB_DAMP] = 0.5f;
	globals[G_REVERB_WIDTH] = 1.0f;
	globals[G_REVERB_MIX] = 0.18f;
}

SynthPlayback::~SynthPlayback() {
	for (VoiceGraph *g : graphs) {
		delete g;
	}
	graphs.clear();
}

void SynthPlayback::_start(double p_from_pos) {
	sample_rate = AudioServer::get_singleton()->get_mix_rate();

	for (VoiceGraph *g : graphs) {
		delete g;
	}
	graphs.assign(NUM_VOICES, nullptr);
	slots.assign(NUM_VOICES, Slot());
	for (int i = 0; i < NUM_VOICES; ++i) {
		graphs[i] = new VoiceGraph();
		graphs[i]->build(patch, sample_rate, MAX_BLOCK);
	}

	delay.prepare(sample_rate, 2.0f);
	reverb.prepare(sample_rate);
	mix_buf.assign(MAX_BLOCK, 0.0f);
	fx_l.assign(MAX_BLOCK, 0.0f);
	fx_r.assign(MAX_BLOCK, 0.0f);

	position = p_from_pos;
	playing = true;
}

void SynthPlayback::_stop() {
	playing = false;
}

bool SynthPlayback::_is_playing() const {
	return playing;
}

double SynthPlayback::_get_playback_position() const {
	return position;
}

void SynthPlayback::rebuild_all() {
	for (int i = 0; i < NUM_VOICES; ++i) {
		graphs[i]->build(patch, sample_rate, MAX_BLOCK);
		slots[i].active = false; // structural change: drop held voices
	}
}

void SynthPlayback::relink_all() {
	for (int i = 0; i < NUM_VOICES; ++i) {
		graphs[i]->relink(patch);
	}
}

void SynthPlayback::note_on(int midi, float velocity) {
	int idx = -1;
	for (int i = 0; i < NUM_VOICES; ++i) {
		if (!slots[i].active) {
			idx = i;
			break;
		}
	}
	if (idx < 0) {
		uint64_t best = UINT64_MAX;
		for (int i = 0; i < NUM_VOICES; ++i) {
			if (slots[i].start < best) {
				best = slots[i].start;
				idx = i;
			}
		}
	}
	graphs[idx]->reset_voice();
	Slot &s = slots[idx];
	s.active = true;
	s.midi = midi;
	s.start = counter++;
	s.silence = 0;
	s.gate = 1.0f;
	s.pitch = midi_to_freq(midi);
	s.vel = velocity;
}

void SynthPlayback::note_off(int midi) {
	for (int i = 0; i < NUM_VOICES; ++i) {
		if (slots[i].active && slots[i].gate > 0.5f && slots[i].midi == midi) {
			slots[i].gate = 0.0f;
		}
	}
}

void SynthPlayback::drain_commands() {
	if (!state) {
		return;
	}
	Command cmd;
	while (state->commands.pop(cmd)) {
		switch (cmd.type) {
			case Command::ADD_MODULE:
				patch.add_module(cmd.a, static_cast<int>(cmd.b));
				need_rebuild = true;
				break;
			case Command::REMOVE_MODULE:
				patch.remove_module(cmd.a);
				need_rebuild = true;
				break;
			case Command::CONNECT:
				patch.connect(cmd.a, static_cast<int>(cmd.b), cmd.c, static_cast<int>(cmd.d));
				need_reroute = true;
				break;
			case Command::DISCONNECT:
				patch.disconnect(cmd.a, static_cast<int>(cmd.b), cmd.c, static_cast<int>(cmd.d));
				need_reroute = true;
				break;
			case Command::SET_PARAM: {
				ModuleSpec *spec = patch.find(cmd.a);
				if (spec && cmd.b < static_cast<uint32_t>(MAX_PARAMS)) {
					spec->params[cmd.b] = cmd.value;
				}
			} break;
			case Command::NOTE_ON:
				note_on(static_cast<int>(cmd.a), cmd.value);
				break;
			case Command::NOTE_OFF:
				note_off(static_cast<int>(cmd.a));
				break;
			case Command::SET_GLOBAL:
				if (cmd.a < static_cast<uint32_t>(G_COUNT)) {
					globals[cmd.a] = cmd.value;
				}
				break;
			case Command::CLEAR_PATCH:
				patch.modules.clear();
				patch.connections.clear();
				need_rebuild = true;
				break;
			case Command::SEQ_PLAY:
				if (cmd.value > 0.5f) {
					seq.playing = true;
					seq.step = -1;
					seq.to_step = 0.0;
					seq.to_off = 1e18;
					seq.active = -1;
				} else {
					if (seq.active >= 0) {
						note_off(seq.active);
					}
					seq.active = -1;
					seq.playing = false;
				}
				break;
			case Command::SEQ_BPM:
				seq.bpm = cmd.value;
				break;
			case Command::SEQ_GATE:
				seq.gate = cmd.value;
				break;
			case Command::SEQ_STEP:
				if (cmd.a < static_cast<uint32_t>(Sequencer::MAX_STEPS)) {
					seq.on[cmd.a] = cmd.b != 0;
					seq.note[cmd.a] = static_cast<int>(cmd.value);
				}
				break;
			case Command::SEQ_ENABLE:
				seq.enabled = cmd.value > 0.5f;
				break;
			default:
				break;
		}
	}
}

int32_t SynthPlayback::_mix(AudioFrame *p_buffer, float p_rate_scale, int32_t p_frames) {
	drain_commands();

	// Apply structural / routing changes once, after the whole command batch.
	if (need_rebuild) {
		rebuild_all();
		need_rebuild = false;
		need_reroute = false;
	} else if (need_reroute) {
		relink_all();
		need_reroute = false;
	}

	if (!playing) {
		for (int32_t i = 0; i < p_frames; ++i) {
			p_buffer[i].left = 0.0f;
			p_buffer[i].right = 0.0f;
		}
		return p_frames;
	}

	delay.set_time(globals[G_DELAY_TIME]);
	delay.set_feedback(globals[G_DELAY_FEEDBACK]);
	delay.set_mix(globals[G_DELAY_MIX]);
	reverb.set_room(globals[G_REVERB_ROOM]);
	reverb.set_damp(globals[G_REVERB_DAMP]);
	reverb.set_width(globals[G_REVERB_WIDTH]);
	reverb.set_mix(globals[G_REVERB_MIX]);

	const float silence_thresh = 1e-4f;
	const int silence_limit = static_cast<int>(sample_rate * 0.25);

	int32_t offset = 0;
	int32_t remaining = p_frames;
	while (remaining > 0) {
		// Sequencer: apply any events due at this exact sample boundary.
		if (seq.playing) {
			const double slen = seq.step_len(sample_rate);
			if (seq.to_step <= 0.0) {
				if (seq.active >= 0) {
					note_off(seq.active);
					seq.active = -1;
				}
				seq.step = (seq.step + 1) % (seq.count > 0 ? seq.count : 1);
				seq.to_step += slen;
				if (seq.on[seq.step]) {
					if (seq.enabled) {
						note_on(seq.note[seq.step], 0.9f);
						seq.active = seq.note[seq.step];
					}
					seq.to_off = slen * seq.gate;
				} else {
					seq.to_off = 1e18;
				}
			}
			if (seq.active >= 0 && seq.to_off <= 0.0) {
				note_off(seq.active);
				seq.active = -1;
				seq.to_off = 1e18;
			}
		}

		int n = remaining < MAX_BLOCK ? remaining : MAX_BLOCK;
		if (seq.playing) {
			int ts = static_cast<int>(std::ceil(seq.to_step));
			if (ts < 1) {
				ts = 1;
			}
			if (ts < n) {
				n = ts;
			}
			if (seq.active >= 0) {
				int to = static_cast<int>(std::ceil(seq.to_off));
				if (to < 1) {
					to = 1;
				}
				if (to < n) {
					n = to;
				}
			}
		}

		for (int i = 0; i < n; ++i) {
			mix_buf[i] = 0.0f;
		}

		for (int vi = 0; vi < NUM_VOICES; ++vi) {
			Slot &s = slots[vi];
			if (!s.active) {
				continue;
			}
			VoiceContext ctx;
			ctx.sr = sample_rate;
			ctx.pitch_hz = s.pitch;
			ctx.gate = s.gate;
			ctx.velocity = s.vel;
			graphs[vi]->process(n, ctx);

			const float *out = graphs[vi]->output();
			float peak = 0.0f;
			if (out) {
				for (int i = 0; i < n; ++i) {
					mix_buf[i] += out[i];
					const float a = out[i] < 0.0f ? -out[i] : out[i];
					if (a > peak) {
						peak = a;
					}
				}
			}

			// Free the voice once it's released and gone quiet.
			if (s.gate < 0.5f && peak < silence_thresh) {
				s.silence += n;
				if (s.silence > silence_limit) {
					s.active = false;
				}
			} else {
				s.silence = 0;
			}
		}

		// Global FX: mono mix -> stereo ping-pong delay -> reverb.
		delay.process_block(mix_buf.data(), fx_l.data(), fx_r.data(), n);
		reverb.process_block(fx_l.data(), fx_r.data(), n);

		const float target_gain = globals[G_MASTER_GAIN];
		for (int i = 0; i < n; ++i) {
			gain += (target_gain - gain) * 0.002f;
			p_buffer[offset + i].left = fx_l[i] * gain;
			p_buffer[offset + i].right = fx_r[i] * gain;
		}

		if (seq.playing) {
			seq.to_step -= n;
			if (seq.active >= 0) {
				seq.to_off -= n;
			}
		}

		offset += n;
		remaining -= n;
	}

	position += static_cast<double>(p_frames) / sample_rate;
	return p_frames;
}
