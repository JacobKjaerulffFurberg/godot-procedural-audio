#ifndef SYNTH_ENGINE_H
#define SYNTH_ENGINE_H

#include <memory>

#include <godot_cpp/classes/audio_stream.hpp>
#include <godot_cpp/classes/audio_stream_playback.hpp>
#include <godot_cpp/variant/string.hpp>

#include "dsp/engine_state.h"

namespace godot {

// GDScript-facing control surface (an AudioStream). All methods just enqueue
// lock-free commands consumed by SynthPlayback on the audio thread. The patch
// (modules + connections) is authored here from the UI; the engine mirrors it.
class SynthEngine : public AudioStream {
	GDCLASS(SynthEngine, AudioStream)

protected:
	static void _bind_methods();

public:
	SynthEngine();
	~SynthEngine();

	// Graph editing.
	void add_module(int id, int type);
	void remove_module(int id);
	void connect_ports(int src_id, int src_port, int dst_id, int dst_port);
	void disconnect_ports(int src_id, int src_port, int dst_id, int dst_port);
	void set_module_param(int id, int param_index, float value);
	void clear_patch();

	// Performance + globals.
	void note_on(int midi, float velocity);
	void note_off(int midi);
	void set_global(int id, float value);

	// Per-module sample-accurate step sequencers (clock in the audio thread).
	void seq_play(bool playing);                          // global transport
	void seq_set_bpm(int seq_id, float bpm);
	void seq_set_gate(int seq_id, float gate);
	void seq_set_swing(int seq_id, float swing);
	void seq_set_step(int seq_id, int index, bool on, int note);
	void seq_enable(bool enabled);                        // master mute ("armed")

	// Drain audio-thread events on the main thread, emitting "sequencer_step".
	// Call once per frame (from _process).
	void poll_events();

	String version() const;

	// AudioStream interface.
	Ref<AudioStreamPlayback> _instantiate_playback() const override;
	String _get_stream_name() const override;

private:
	void push(const synth::Command &cmd);
	std::shared_ptr<synth::EngineState> state;
};

} // namespace godot

#endif // SYNTH_ENGINE_H
