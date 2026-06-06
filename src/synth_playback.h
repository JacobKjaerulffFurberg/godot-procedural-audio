#ifndef SYNTH_PLAYBACK_H
#define SYNTH_PLAYBACK_H

#include <cstdint>
#include <memory>
#include <vector>

#include <godot_cpp/classes/audio_stream_playback.hpp>

#include "dsp/delay.h"
#include "dsp/engine_state.h"
#include "dsp/lfo.h"
#include "dsp/params.h"
#include "dsp/reverb.h"
#include "dsp/voice.h"

namespace godot {

// Lives on the audio thread once playing. _mix() runs the whole polyphonic
// engine: drain commands -> compute global LFO -> sum active voices -> output.
class SynthPlayback : public AudioStreamPlayback {
	GDCLASS(SynthPlayback, AudioStreamPlayback)

protected:
	static void _bind_methods() {}

public:
	SynthPlayback();
	~SynthPlayback() = default;

	void set_state(const std::shared_ptr<synth::EngineState> &p_state) { state = p_state; }

	void _start(double p_from_pos) override;
	void _stop() override;
	bool _is_playing() const override;
	double _get_playback_position() const override;
	int32_t _mix(AudioFrame *p_buffer, float p_rate_scale, int32_t p_frames) override;

private:
	void drain_commands();
	void note_on(int midi, float velocity);
	void note_off(int midi);

	static const int NUM_VOICES = 16;
	static const int MAX_BLOCK = 1024;

	std::shared_ptr<synth::EngineState> state;
	synth::SynthParams params;
	std::vector<synth::Voice> voices;
	std::vector<uint64_t> voice_start; // allocation order, for note stealing
	synth::LFO lfo;
	synth::StereoDelay delay;
	synth::Freeverb reverb;
	std::vector<float> lfo_buf;
	std::vector<float> mix_buf;
	std::vector<float> fx_l;
	std::vector<float> fx_r;

	uint64_t counter = 1;
	double sample_rate = 48000.0;
	double position = 0.0;
	float gain = 0.25f;
	bool playing = false;
};

} // namespace godot

#endif // SYNTH_PLAYBACK_H
