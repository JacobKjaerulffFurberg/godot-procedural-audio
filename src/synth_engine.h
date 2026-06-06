#ifndef SYNTH_ENGINE_H
#define SYNTH_ENGINE_H

#include <memory>

#include <godot_cpp/classes/audio_stream.hpp>
#include <godot_cpp/classes/audio_stream_playback.hpp>
#include <godot_cpp/variant/string.hpp>

#include "dsp/engine_state.h"

namespace godot {

// Control-side object exposed to GDScript. Assign an instance to an
// AudioStreamPlayer.stream and call play(); the methods below push commands to
// the audio thread over a lock-free queue. It is an AudioStream so Godot's audio
// server pulls audio from our SynthPlayback.
class SynthEngine : public AudioStream {
	GDCLASS(SynthEngine, AudioStream)

public:
	enum Waveform { SINE = 0, SAW = 1, SQUARE = 2 };

protected:
	static void _bind_methods();

public:
	SynthEngine();
	~SynthEngine();

	// Control API (callable from any thread; just enqueues).
	void note_on(int p_midi, float p_velocity); // gate a polyphonic voice
	void note_off(int p_midi);                   // release voices on that note
	void set_param(int p_id, float p_value);     // p_id = ParamId (see params.h)
	void set_gain(float p_linear);               // convenience -> P_MASTER_GAIN
	void set_waveform(int p_waveform);           // convenience -> P_OSC_WAVEFORM

	String version() const;

	// AudioStream interface.
	Ref<AudioStreamPlayback> _instantiate_playback() const override;
	String _get_stream_name() const override;

private:
	std::shared_ptr<synth::EngineState> state;
};

} // namespace godot

VARIANT_ENUM_CAST(godot::SynthEngine::Waveform);

#endif // SYNTH_ENGINE_H
