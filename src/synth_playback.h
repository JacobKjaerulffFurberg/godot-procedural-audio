#ifndef SYNTH_PLAYBACK_H
#define SYNTH_PLAYBACK_H

#include <cstdint>
#include <memory>
#include <vector>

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

	// Sample-accurate step sequencer (one per engine). The clock advances in
	// _mix; events are applied at exact sample offsets by splitting the render.
	struct Sequencer {
		static const int MAX_STEPS = 32;
		bool playing = false;
		bool enabled = true;
		int count = 16;
		float bpm = 120.0f;
		float gate = 0.5f;
		bool on[MAX_STEPS];
		int note[MAX_STEPS];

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
		double step_len(double sr) const { return sr * 60.0 / (bpm > 1.0f ? bpm : 1.0f) / 4.0; }
	};

	void drain_commands();
	void note_on(int midi, float velocity);
	void note_off(int midi);
	void rebuild_all();
	void relink_all();

	static const int NUM_VOICES = 16;
	static const int MAX_BLOCK = 1024;

	std::shared_ptr<synth::EngineState> state;

	synth::Patch patch;
	std::vector<synth::VoiceGraph *> graphs;
	std::vector<Slot> slots;
	Sequencer seq;

	float globals[synth::G_COUNT];

	synth::StereoDelay delay;
	synth::Freeverb reverb;
	std::vector<float> mix_buf;
	std::vector<float> fx_l;
	std::vector<float> fx_r;

	bool need_rebuild = false;
	bool need_reroute = false;

	uint64_t counter = 1;
	double sample_rate = 48000.0;
	double position = 0.0;
	float gain = 0.25f;
	bool playing = false;
};

} // namespace godot

#endif // SYNTH_PLAYBACK_H
