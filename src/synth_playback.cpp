#include "synth_playback.h"

#include <cstdint>

#include <godot_cpp/classes/audio_server.hpp>

using namespace godot;
using namespace synth;

SynthPlayback::SynthPlayback() {
	params.set_defaults();
}

void SynthPlayback::_start(double p_from_pos) {
	sample_rate = AudioServer::get_singleton()->get_mix_rate();
	lfo.set_sample_rate(sample_rate);

	voices.assign(NUM_VOICES, Voice());
	voice_start.assign(NUM_VOICES, 0);
	for (int i = 0; i < NUM_VOICES; ++i) {
		// Distinct noise seeds so stacked voices aren't correlated.
		voices[i].prepare(sample_rate, 0x9E3779B9u * static_cast<uint32_t>(i + 1));
	}
	lfo_buf.assign(MAX_BLOCK, 0.0f);
	mix_buf.assign(MAX_BLOCK, 0.0f);
	fx_l.assign(MAX_BLOCK, 0.0f);
	fx_r.assign(MAX_BLOCK, 0.0f);

	delay.prepare(sample_rate, 2.0f);
	reverb.prepare(sample_rate);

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

void SynthPlayback::note_on(int midi, float velocity) {
	int idx = -1;
	// Prefer a free voice.
	for (int i = 0; i < NUM_VOICES; ++i) {
		if (!voices[i].active()) {
			idx = i;
			break;
		}
	}
	// Otherwise steal the oldest.
	if (idx < 0) {
		uint64_t best = UINT64_MAX;
		for (int i = 0; i < NUM_VOICES; ++i) {
			if (voice_start[i] < best) {
				best = voice_start[i];
				idx = i;
			}
		}
	}
	voices[idx].note_on(midi, velocity, params);
	voice_start[idx] = counter++;
}

void SynthPlayback::note_off(int midi) {
	for (int i = 0; i < NUM_VOICES; ++i) {
		if (voices[i].active() && !voices[i].releasing() && voices[i].midi() == midi) {
			voices[i].note_off();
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
			case Command::SET_PARAM:
				if (cmd.target < static_cast<uint32_t>(P_COUNT)) {
					params.v[cmd.target] = cmd.value;
				}
				break;
			case Command::SET_GAIN:
				params.v[P_MASTER_GAIN] = cmd.value;
				break;
			case Command::SET_WAVEFORM:
				params.v[P_OSC_WAVEFORM] = cmd.value;
				break;
			case Command::NOTE_ON:
				note_on(static_cast<int>(cmd.target), cmd.value);
				break;
			case Command::NOTE_OFF:
				note_off(static_cast<int>(cmd.target));
				break;
			default:
				break;
		}
	}
}

int32_t SynthPlayback::_mix(AudioFrame *p_buffer, float p_rate_scale, int32_t p_frames) {
	drain_commands();

	if (!playing) {
		for (int32_t i = 0; i < p_frames; ++i) {
			p_buffer[i].left = 0.0f;
			p_buffer[i].right = 0.0f;
		}
		return p_frames;
	}

	lfo.set_rate(params.v[P_LFO_RATE]);
	lfo.set_waveform(static_cast<int>(params.v[P_LFO_WAVEFORM]));

	// Global FX parameters (updated once per call).
	delay.set_time(params.v[P_DELAY_TIME]);
	delay.set_feedback(params.v[P_DELAY_FEEDBACK]);
	delay.set_mix(params.v[P_DELAY_MIX]);
	reverb.set_room(params.v[P_REVERB_ROOM]);
	reverb.set_damp(params.v[P_REVERB_DAMP]);
	reverb.set_width(params.v[P_REVERB_WIDTH]);
	reverb.set_mix(params.v[P_REVERB_MIX]);

	int32_t offset = 0;
	int32_t remaining = p_frames;
	while (remaining > 0) {
		const int n = remaining < MAX_BLOCK ? remaining : MAX_BLOCK;

		// Global LFO + clear the mix accumulator for this sub-block.
		for (int i = 0; i < n; ++i) {
			lfo_buf[i] = lfo.process();
			mix_buf[i] = 0.0f;
		}

		// Sum all active voices.
		for (int v = 0; v < NUM_VOICES; ++v) {
			if (voices[v].active()) {
				voices[v].process_block(params, lfo_buf.data(), mix_buf.data(), n);
			}
		}

		// Global FX chain: mono voice mix -> stereo ping-pong delay -> reverb.
		delay.process_block(mix_buf.data(), fx_l.data(), fx_r.data(), n);
		reverb.process_block(fx_l.data(), fx_r.data(), n);

		// Master gain (smoothed) -> stereo output.
		const float target_gain = params.v[P_MASTER_GAIN];
		for (int i = 0; i < n; ++i) {
			gain += (target_gain - gain) * 0.002f;
			p_buffer[offset + i].left = fx_l[i] * gain;
			p_buffer[offset + i].right = fx_r[i] * gain;
		}

		offset += n;
		remaining -= n;
	}

	position += static_cast<double>(p_frames) / sample_rate;
	return p_frames;
}
