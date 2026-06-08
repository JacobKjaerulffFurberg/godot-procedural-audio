#ifndef SYNTH_PLAYBACK_H
#define SYNTH_PLAYBACK_H

#include <algorithm>
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

#include <godot_cpp/classes/audio_frame.hpp>
#include <godot_cpp/classes/audio_stream_playback.hpp>

#include "dsp/delay.h"
#include "dsp/engine_state.h"
#include "dsp/graph.h"
#include "dsp/graph_module.h"
#include "dsp/reverb.h"

namespace godot {

// Audio-thread engine. Owns the Patch (mutated only here, via commands) and N
// VoiceGraph instances. _mix(): drain commands -> (re)build/route if needed ->
// sum active voices -> global FX -> output.
class SynthPlayback : public AudioStreamPlayback {
	GDCLASS(SynthPlayback, AudioStreamPlayback)

protected:
	static void _bind_methods() {}

public:
	SynthPlayback();
	~SynthPlayback();

	void set_state(const std::shared_ptr<synth::EngineState> &p_state) { state = p_state; }

	void _start(double p_from_pos) override;
	void _stop() override;
	bool _is_playing() const override;
	double _get_playback_position() const override;
	int32_t _mix(AudioFrame *p_buffer, float p_rate_scale, int32_t p_frames) override;

private:
	struct Slot {
		bool active = false;
		int midi = -1;
		uint64_t start = 0;
		int silence = 0;
		float gate = 0.0f;
		float pitch = 440.0f;
		float vel = 1.0f;
	};

	// One sample-accurate step sequencer per MOD_SEQUENCER node (keyed by module
	// id). Each has its own pattern, bpm, gate and swing. The clock advances in
	// _mix; events land on exact samples by splitting the render at boundaries.
	struct Sequencer {
		static const int MAX_STEPS = 32;
		int count = 16;
		float gate = 0.5f;
		float swing = 0.0f; // 0..~0.75: delays off-beat (odd) steps
		bool on[MAX_STEPS];
		int note[MAX_STEPS];

		bool routed = false; // patched (through any MIDI effects) into a Voices module
		int transpose = 0;   // accumulated semitone offset along the MIDI path

		int step = -1;
		double to_step = 0.0; // samples until next step boundary
		double to_off = 1e18; // samples until current note-off
		int active = -1;      // currently sounding midi note (-1 = none)

		Sequencer() {
			for (int i = 0; i < MAX_STEPS; ++i) {
				on[i] = false;
				note[i] = 60;
			}
		}
		// 16th-note length at the global tempo.
		double step_len(double sr, float bpm) const { return sr * 60.0 / (bpm > 1.0f ? bpm : 1.0f) / 4.0; }
		// Swung duration of a step: on-beats stretch, off-beats shrink.
		double dur(int s, double sr, float bpm) const {
			double L = step_len(sr, bpm);
			double sw = swing < 0.0f ? 0.0 : (swing > 0.9f ? 0.9 : swing);
			return (s % 2 == 0) ? L * (1.0 + sw) : L * (1.0 - sw);
		}
	};

	// One arpeggiator per MOD_MIDI_ARP node (keyed by id). Holds the set of keys
	// currently held (from the keyboard) and clocks through them. Its tunable
	// params (bpm/division/mode/octaves/gate) live in the patch spec, read live.
	struct Arpeggiator {
		bool routed = false;
		int transpose = 0;        // semitones from arp output -> Voices
		std::vector<int> held;    // sorted, unique held notes

		bool running = false;     // true once aligned to the clock for the current hold
		int step = -1;
		double to_step = 0.0;
		double to_off = 1e18;
		int active = -1;          // currently sounding note
		uint32_t rng = 0x2545F491u;

		void add_held(int n) {
			auto it = std::lower_bound(held.begin(), held.end(), n);
			if (it == held.end() || *it != n) {
				held.insert(it, n);
			}
		}
		void remove_held(int n) {
			auto it = std::lower_bound(held.begin(), held.end(), n);
			if (it != held.end() && *it == n) {
				held.erase(it);
			}
		}
		// MIDI note for the current step given mode (0 up,1 down,2 updown,3 random)
		// and octave range. Returns -1 if nothing is held.
		int note_for(int s, int mode, int octaves) {
			const int base = static_cast<int>(held.size());
			if (base == 0) {
				return -1;
			}
			const int oct = octaves < 1 ? 1 : octaves;
			const int size = base * oct;
			int idx;
			switch (mode) {
				case 1: idx = size - 1 - (((s % size) + size) % size); break;
				case 2: {
					const int period = size <= 1 ? 1 : (2 * size - 2);
					const int pos = ((s % period) + period) % period;
					idx = pos < size ? pos : (2 * size - 2 - pos);
				} break;
				case 3:
					rng = rng * 1664525u + 1013904223u;
					idx = static_cast<int>((rng >> 8) % static_cast<uint32_t>(size));
					break;
				default: idx = ((s % size) + size) % size; break;
			}
			return held[idx % base] + 12 * (idx / base);
		}
	};

	void drain_commands();
	void note_on(int midi, float velocity);
	void note_off(int midi);
	void set_voices(int n); // resize the voice pool (allocates; rare, off the hot path)
	void rebuild_all();
	void relink_all();
	void recompute_routing(); // scans patch: is Keyboard/Sequencer patched to Voices?
	bool trace_to_voices(uint32_t start_id, int &transpose); // follow MIDI chain to Voices
	bool trace_keyboard(uint32_t start_id, int &transpose, int &arp_id); // detect an arp on the path

	static const int MAX_BLOCK = 1024;
	int num_voices = 16; // polyphony (1 = mono .. 32); changeable via SET_VOICES

	std::shared_ptr<synth::EngineState> state;

	synth::Patch patch;              // per-voice graph
	synth::Patch master_patch;       // post-mix master graph (Delay/Reverb)
	std::vector<synth::VoiceGraph *> graphs;
	synth::VoiceGraph *master_graph = nullptr;
	std::vector<Slot> slots;
	std::unordered_map<uint32_t, Sequencer> seqs; // keyed by MOD_SEQUENCER module id
	std::unordered_map<uint32_t, Arpeggiator> arps; // keyed by MOD_MIDI_ARP module id
	bool seq_playing = false;
	double master_phase = 0.0; // samples since last transport start (arp grid alignment)

	float globals[synth::G_COUNT];

	std::vector<float> mix_l;
	std::vector<float> mix_r;

	bool need_rebuild = false;
	bool need_reroute = false;
	bool need_master_rebuild = false;
	bool need_master_reroute = false;
	bool master_enabled = true; // per-synth master gate (the "armed" toggle)
	bool kbd_routed = false;    // a Keyboard module is patched into a Voices module
	int kbd_transpose = 0;      // semitone offset along Keyboard's MIDI path
	int kbd_arp_id = -1;        // arp intercepting the keyboard, or -1 for direct

	uint64_t counter = 1;
	double sample_rate = 48000.0;
	double position = 0.0;
	float gain = 0.25f;
	bool playing = false;
};

} // namespace godot

#endif // SYNTH_PLAYBACK_H
