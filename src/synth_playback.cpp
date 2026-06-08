#include "synth_playback.h"

#include <cmath>
#include <cstdint>

#include <godot_cpp/classes/audio_server.hpp>

using namespace godot;
using namespace synth;

static inline float midi_to_freq(int midi) {
	return 440.0f * std::exp2((static_cast<float>(midi) - 69.0f) / 12.0f);
}

// Master-section modules run in the post-mix graph, not the per-voice graph.
static inline bool is_master_type(int t) {
	return t == MOD_MASTER_IN || t == MOD_DELAY || t == MOD_REVERB || t == MOD_MASTER_OUT || t == MOD_SCOPE;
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
	globals[G_BPM] = 120.0f;
}

SynthPlayback::~SynthPlayback() {
	for (VoiceGraph *g : graphs) {
		delete g;
	}
	graphs.clear();
	delete master_graph;
	master_graph = nullptr;
}

void SynthPlayback::_start(double p_from_pos) {
	sample_rate = AudioServer::get_singleton()->get_mix_rate();

	for (VoiceGraph *g : graphs) {
		delete g;
	}
	graphs.assign(num_voices, nullptr);
	slots.assign(num_voices, Slot());
	for (int i = 0; i < num_voices; ++i) {
		graphs[i] = new VoiceGraph();
		graphs[i]->build(patch, sample_rate, MAX_BLOCK);
	}

	delete master_graph;
	master_graph = new VoiceGraph();
	master_graph->build(master_patch, sample_rate, MAX_BLOCK);

	mix_l.assign(MAX_BLOCK, 0.0f);
	mix_r.assign(MAX_BLOCK, 0.0f);

	recompute_routing();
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
	for (int i = 0; i < num_voices; ++i) {
		graphs[i]->build(patch, sample_rate, MAX_BLOCK);
		slots[i].active = false; // structural change: drop held voices
	}
}

void SynthPlayback::set_voices(int n) {
	if (n < 1) {
		n = 1;
	} else if (n > 32) {
		n = 32;
	}
	if (n == num_voices) {
		return;
	}
	for (VoiceGraph *g : graphs) {
		delete g;
	}
	graphs.assign(n, nullptr);
	slots.assign(n, Slot());
	num_voices = n;
	for (int i = 0; i < n; ++i) {
		graphs[i] = new VoiceGraph();
		graphs[i]->build(patch, sample_rate, MAX_BLOCK);
	}
}

void SynthPlayback::relink_all() {
	for (int i = 0; i < num_voices; ++i) {
		graphs[i]->relink(patch);
	}
}

// Follow MIDI connections from start_id, summing transpose through any
// MOD_MIDI_TRANSPOSE modules, until a MOD_VOICES is reached.
bool SynthPlayback::trace_to_voices(uint32_t start_id, int &transpose) {
	transpose = 0;
	uint32_t cur = start_id;
	for (int guard = 0; guard < 64; ++guard) {
		bool found = false;
		for (const Connection &c : patch.connections) {
			if (c.src_id != cur) {
				continue;
			}
			ModuleSpec *d = patch.find(c.dst_id);
			if (!d) {
				continue;
			}
			if (d->type == MOD_VOICES) {
				return true;
			}
			if (d->type == MOD_MIDI_TRANSPOSE) {
				transpose += static_cast<int>(d->params[0]);
				cur = c.dst_id;
				found = true;
				break;
			}
		}
		if (!found) {
			return false;
		}
	}
	return false;
}

// Like trace_to_voices, but for the keyboard: stops at the first arpeggiator it
// meets (so keyboard notes feed that arp), and reports it via [param arp_id].
bool SynthPlayback::trace_keyboard(uint32_t start_id, int &transpose, int &arp_id) {
	transpose = 0;
	arp_id = -1;
	uint32_t cur = start_id;
	for (int guard = 0; guard < 64; ++guard) {
		bool found = false;
		for (const Connection &c : patch.connections) {
			if (c.src_id != cur) {
				continue;
			}
			ModuleSpec *d = patch.find(c.dst_id);
			if (!d) {
				continue;
			}
			if (d->type == MOD_VOICES) {
				return true;
			}
			if (d->type == MOD_MIDI_ARP) {
				arp_id = static_cast<int>(c.dst_id);
				return true; // keyboard feeds the arp
			}
			if (d->type == MOD_MIDI_TRANSPOSE) {
				transpose += static_cast<int>(d->params[0]);
				cur = c.dst_id;
				found = true;
				break;
			}
		}
		if (!found) {
			return false;
		}
	}
	return false;
}

void SynthPlayback::recompute_routing() {
	kbd_routed = false;
	kbd_transpose = 0;
	kbd_arp_id = -1;
	for (auto &kv : seqs) {
		kv.second.routed = false;
		kv.second.transpose = 0;
	}
	for (auto &kv : arps) {
		kv.second.routed = false;
		kv.second.transpose = 0;
	}
	for (const ModuleSpec &m : patch.modules) {
		if (m.type == MOD_KEYBOARD) {
			int t = 0;
			int a = -1;
			if (!kbd_routed && trace_keyboard(m.id, t, a)) {
				kbd_routed = true;
				kbd_transpose = t;
				kbd_arp_id = a;
			}
		} else if (m.type == MOD_SEQUENCER) {
			auto it = seqs.find(m.id);
			if (it != seqs.end()) {
				int t = 0;
				if (trace_to_voices(m.id, t)) {
					it->second.routed = true;
					it->second.transpose = t;
				}
			}
		} else if (m.type == MOD_MIDI_ARP) {
			auto it = arps.find(m.id);
			if (it != arps.end()) {
				int t = 0;
				if (trace_to_voices(m.id, t)) {
					it->second.routed = true;
					it->second.transpose = t;
				}
			}
		}
	}
}

void SynthPlayback::note_on(int midi, float velocity) {
	int idx = -1;
	for (int i = 0; i < num_voices; ++i) {
		if (!slots[i].active) {
			idx = i;
			break;
		}
	}
	if (idx < 0) {
		uint64_t best = UINT64_MAX;
		for (int i = 0; i < num_voices; ++i) {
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
	for (int i = 0; i < num_voices; ++i) {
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
			case Command::ADD_MODULE: {
				const int type = static_cast<int>(cmd.b);
				// cmd.c != 0 forces a dual-domain insert (drive/bitcrush/ring/
				// chorus) into the master graph instead of the per-voice graph.
				if (is_master_type(type) || cmd.c != 0) {
					master_patch.add_module(cmd.a, type);
					need_master_rebuild = true;
				} else {
					patch.add_module(cmd.a, type);
					if (type == MOD_SEQUENCER) {
						seqs[cmd.a] = Sequencer();
					} else if (type == MOD_MIDI_ARP) {
						arps[cmd.a] = Arpeggiator();
					}
					need_rebuild = true;
				}
			} break;
			case Command::REMOVE_MODULE:
				if (patch.find(cmd.a)) {
					patch.remove_module(cmd.a);
					seqs.erase(cmd.a);
					arps.erase(cmd.a);
					need_rebuild = true;
				} else if (master_patch.find(cmd.a)) {
					master_patch.remove_module(cmd.a);
					need_master_rebuild = true;
				}
				break;
			case Command::CONNECT:
				if (master_patch.find(cmd.a)) {
					master_patch.connect(cmd.a, static_cast<int>(cmd.b), cmd.c, static_cast<int>(cmd.d));
					need_master_reroute = true;
				} else {
					patch.connect(cmd.a, static_cast<int>(cmd.b), cmd.c, static_cast<int>(cmd.d));
					need_reroute = true;
				}
				break;
			case Command::DISCONNECT:
				if (master_patch.find(cmd.a)) {
					master_patch.disconnect(cmd.a, static_cast<int>(cmd.b), cmd.c, static_cast<int>(cmd.d));
					need_master_reroute = true;
				} else {
					patch.disconnect(cmd.a, static_cast<int>(cmd.b), cmd.c, static_cast<int>(cmd.d));
					need_reroute = true;
				}
				break;
			case Command::SET_PARAM: {
				ModuleSpec *spec = patch.find(cmd.a);
				if (!spec) {
					spec = master_patch.find(cmd.a);
				}
				if (spec && cmd.b < static_cast<uint32_t>(MAX_PARAMS)) {
					spec->params[cmd.b] = cmd.value;
					if (spec->type == MOD_MIDI_TRANSPOSE) {
						recompute_routing(); // transpose amount feeds routing
					}
				}
			} break;
			case Command::NOTE_ON:
				// Keyboard notes only sound if the keyboard reaches a Voices module.
				if (master_enabled && kbd_routed) {
					const int note = static_cast<int>(cmd.a) + kbd_transpose;
					if (kbd_arp_id >= 0) {
						auto it = arps.find(static_cast<uint32_t>(kbd_arp_id));
						if (it != arps.end()) {
							it->second.add_held(note); // arp clocks it out
						}
					} else {
						note_on(note, cmd.value);
					}
				}
				break;
			case Command::NOTE_OFF: {
				const int note = static_cast<int>(cmd.a) + kbd_transpose;
				if (kbd_arp_id >= 0) {
					auto it = arps.find(static_cast<uint32_t>(kbd_arp_id));
					if (it != arps.end()) {
						it->second.remove_held(note);
					}
				} else {
					note_off(note); // always free
				}
			} break;
			case Command::SET_GLOBAL:
				if (cmd.a < static_cast<uint32_t>(G_COUNT)) {
					globals[cmd.a] = cmd.value;
				}
				break;
			case Command::CLEAR_PATCH:
				patch.modules.clear();
				patch.connections.clear();
				master_patch.modules.clear();
				master_patch.connections.clear();
				seqs.clear();
				arps.clear();
				need_rebuild = true;
				need_master_rebuild = true;
				break;
			case Command::SEQ_PLAY:
				seq_playing = cmd.value > 0.5f;
				master_phase = 0.0; // restart the shared clock
				for (auto &kv : seqs) {
					Sequencer &sq = kv.second;
					if (seq_playing) {
						sq.step = -1;
						sq.to_step = 0.0;
						sq.to_off = 1e18;
						sq.active = -1;
					} else {
						if (sq.active >= 0) {
							note_off(sq.active);
						}
						sq.active = -1;
					}
				}
				// Re-align any sounding arps to the restarted clock.
				for (auto &kv : arps) {
					Arpeggiator &ar = kv.second;
					ar.running = false;
					if (ar.active >= 0) {
						note_off(ar.active);
						ar.active = -1;
					}
				}
				break;
			case Command::SEQ_BPM:
				// BPM is global now (G_BPM); per-sequencer bpm is ignored.
				break;
			case Command::SEQ_GATE: {
				auto it = seqs.find(cmd.a);
				if (it != seqs.end()) {
					it->second.gate = cmd.value;
				}
			} break;
			case Command::SEQ_SWING: {
				auto it = seqs.find(cmd.a);
				if (it != seqs.end()) {
					it->second.swing = cmd.value;
				}
			} break;
			case Command::SEQ_STEP: {
				auto it = seqs.find(cmd.a);
				if (it != seqs.end() && cmd.b < static_cast<uint32_t>(Sequencer::MAX_STEPS)) {
					it->second.on[cmd.b] = cmd.c != 0;
					it->second.note[cmd.b] = static_cast<int>(cmd.value);
				}
			} break;
			case Command::SEQ_ENABLE:
				master_enabled = cmd.value > 0.5f; // "armed" master gate
				break;
			case Command::SEQ_COUNT: {
				auto it = seqs.find(cmd.a);
				if (it != seqs.end()) {
					int cnt = static_cast<int>(cmd.b);
					if (cnt < 1) {
						cnt = 1;
					} else if (cnt > Sequencer::MAX_STEPS) {
						cnt = Sequencer::MAX_STEPS;
					}
					it->second.count = cnt;
				}
			} break;
			case Command::SET_VOICES:
				set_voices(static_cast<int>(cmd.a));
				break;
			default:
				break;
		}
	}
}

int32_t SynthPlayback::_mix(AudioFrame *p_buffer, float p_rate_scale, int32_t p_frames) {
	// Flush denormals on the audio thread (MXCSR is per-thread) so reverb/delay
	// tails never drop into the denormal CPU pit.
	synth::enable_flush_denormals();

	drain_commands();

	// Apply structural / routing changes once, after the whole command batch.
	if (need_rebuild) {
		rebuild_all();
		need_rebuild = false;
		need_reroute = false;
		recompute_routing();
	} else if (need_reroute) {
		relink_all();
		need_reroute = false;
		recompute_routing();
	}
	if (need_master_rebuild) {
		master_graph->build(master_patch, sample_rate, MAX_BLOCK);
		need_master_rebuild = false;
		need_master_reroute = false;
	} else if (need_master_reroute) {
		master_graph->relink(master_patch);
		need_master_reroute = false;
	}

	if (!playing) {
		for (int32_t i = 0; i < p_frames; ++i) {
			p_buffer[i].left = 0.0f;
			p_buffer[i].right = 0.0f;
		}
		return p_frames;
	}

	const float silence_thresh = 1e-4f;
	const int silence_limit = static_cast<int>(sample_rate * 0.25);
	const float bpm = globals[G_BPM] > 1.0f ? globals[G_BPM] : 120.0f; // global tempo

	int32_t offset = 0;
	int32_t remaining = p_frames;
	while (remaining > 0) {
		// Sequencers: fire any events due at this exact sample boundary.
		if (seq_playing) {
			for (auto &kv : seqs) {
				Sequencer &sq = kv.second;
				if (sq.to_step <= 0.0) {
					if (sq.active >= 0) {
						note_off(sq.active);
						sq.active = -1;
					}
					sq.step = (sq.step + 1) % (sq.count > 0 ? sq.count : 1);
					sq.to_step += sq.dur(sq.step, sample_rate, bpm);
					if (sq.on[sq.step]) {
						const int nn = sq.note[sq.step] + sq.transpose;
						if (master_enabled && sq.routed) {
							note_on(nn, 0.9f);
							sq.active = nn;
						}
						sq.to_off = sq.dur(sq.step, sample_rate, bpm) * sq.gate;
						// Notify the main thread (for gameplay sync), even if muted.
						if (state) {
							Event ev;
							ev.type = Event::SEQ_STEP;
							ev.seq_id = kv.first;
							ev.step = static_cast<uint32_t>(sq.step);
							ev.note = nn;
							ev.value = 0.9f;
							state->events.push(ev);
						}
					} else {
						sq.to_off = 1e18;
					}
				}
				if (sq.active >= 0 && sq.to_off <= 0.0) {
					note_off(sq.active);
					sq.active = -1;
					sq.to_off = 1e18;
				}
			}
		}

		// Arpeggiators: clock through held notes (runs whenever keys are held).
		for (auto &kv : arps) {
			Arpeggiator &ar = kv.second;
			ModuleSpec *spec = patch.find(kv.first);
			if (!spec) {
				continue;
			}
			if (ar.held.empty()) {
				if (ar.active >= 0) {
					note_off(ar.active);
					ar.active = -1;
				}
				ar.step = -1;
				ar.to_step = 0.0;
				ar.to_off = 1e18;
				ar.running = false;
				continue;
			}
			int division = static_cast<int>(spec->params[0]);
			if (division < 1) {
				division = 1;
			}
			const int mode = static_cast<int>(spec->params[1]);
			const int octaves = static_cast<int>(spec->params[2]);
			const float gate = spec->params[3];
			const double slen = sample_rate * 60.0 / bpm / division; // global tempo
			if (!ar.running) {
				// Align the first note to the next grid line of the shared clock.
				const double next_line = std::ceil(master_phase / slen) * slen;
				ar.step = -1;
				ar.to_step = next_line - master_phase;
				ar.to_off = 1e18;
				ar.active = -1;
				ar.running = true;
			}
			if (ar.to_step <= 0.0) {
				if (ar.active >= 0) {
					note_off(ar.active);
					ar.active = -1;
				}
				ar.step++;
				ar.to_step += slen;
				const int an = ar.note_for(ar.step, mode, octaves);
				if (an >= 0) {
					const int nn = an + ar.transpose;
					if (master_enabled && ar.routed) {
						note_on(nn, 0.9f);
						ar.active = nn;
					}
					ar.to_off = slen * gate;
					if (state) {
						Event ev;
						ev.type = Event::SEQ_STEP;
						ev.seq_id = kv.first;
						ev.step = static_cast<uint32_t>(ar.step);
						ev.note = nn;
						ev.value = 0.9f;
						state->events.push(ev);
					}
				} else {
					ar.to_off = 1e18;
				}
			}
			if (ar.active >= 0 && ar.to_off <= 0.0) {
				note_off(ar.active);
				ar.active = -1;
				ar.to_off = 1e18;
			}
		}

		int n = remaining < MAX_BLOCK ? remaining : MAX_BLOCK;
		if (seq_playing) {
			for (auto &kv : seqs) {
				Sequencer &sq = kv.second;
				int ts = static_cast<int>(std::ceil(sq.to_step));
				if (ts < 1) {
					ts = 1;
				}
				if (ts < n) {
					n = ts;
				}
				if (sq.active >= 0) {
					int to = static_cast<int>(std::ceil(sq.to_off));
					if (to < 1) {
						to = 1;
					}
					if (to < n) {
						n = to;
					}
				}
			}
		}
		for (auto &kv : arps) {
			Arpeggiator &ar = kv.second;
			if (ar.held.empty()) {
				continue;
			}
			int ts = static_cast<int>(std::ceil(ar.to_step));
			if (ts < 1) {
				ts = 1;
			}
			if (ts < n) {
				n = ts;
			}
			if (ar.active >= 0) {
				int to = static_cast<int>(std::ceil(ar.to_off));
				if (to < 1) {
					to = 1;
				}
				if (to < n) {
					n = to;
				}
			}
		}

		for (int i = 0; i < n; ++i) {
			mix_l[i] = 0.0f;
			mix_r[i] = 0.0f;
		}

		for (int vi = 0; vi < num_voices; ++vi) {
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

			// Voices are stereo: output() = left, output_r() = right (or null =
			// mono, mirror left to right). Sum into the stereo voice mix.
			const float *outL = graphs[vi]->output();
			const float *outR = graphs[vi]->output_r();
			float peak = 0.0f;
			if (outL) {
				for (int i = 0; i < n; ++i) {
					const float l = outL[i];
					const float r = outR ? outR[i] : l;
					mix_l[i] += l;
					mix_r[i] += r;
					const float a = l < 0.0f ? -l : l;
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

		// Master FX section: run the master graph once on the summed stereo mix.
		VoiceContext mctx;
		mctx.sr = sample_rate;
		mctx.master_in = mix_l.data();
		mctx.master_in_r = mix_r.data();
		if (state) {
			mctx.scope = &state->scope;
		}
		master_graph->process(n, mctx);
		// MasterOut exposes a left (in_[0]) and right (in_[1]) channel; a mono
		// patch (or no MasterOut at all) falls back to the dry mix on both sides.
		const float *moL = master_graph->output();
		const float *moR = master_graph->output_r();
		const float *bufL = moL ? moL : mix_l.data();
		const float *bufR = moR ? moR : (moL ? bufL : mix_r.data());

		const float target_gain = globals[G_MASTER_GAIN];
		for (int i = 0; i < n; ++i) {
			gain += (target_gain - gain) * 0.002f;
			float l = bufL[i] * gain;
			float r = bufR[i] * gain;
			// Safety net: a runaway feedback patch can produce NaN/Inf or values
			// past full scale -> never send those to the speakers.
			l = !std::isfinite(l) ? 0.0f : (l > 0.999f ? 0.999f : (l < -0.999f ? -0.999f : l));
			r = !std::isfinite(r) ? 0.0f : (r > 0.999f ? 0.999f : (r < -0.999f ? -0.999f : r));
			p_buffer[offset + i].left = l;
			p_buffer[offset + i].right = r;
		}

		if (seq_playing) {
			for (auto &kv : seqs) {
				Sequencer &sq = kv.second;
				sq.to_step -= n;
				if (sq.active >= 0) {
					sq.to_off -= n;
				}
			}
		}
		for (auto &kv : arps) {
			Arpeggiator &ar = kv.second;
			if (ar.held.empty()) {
				continue;
			}
			ar.to_step -= n;
			if (ar.active >= 0) {
				ar.to_off -= n;
			}
		}
		master_phase += n;

		offset += n;
		remaining -= n;
	}

	position += static_cast<double>(p_frames) / sample_rate;
	return p_frames;
}
