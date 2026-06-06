#ifndef SYNTH_ENGINE_H
#define SYNTH_ENGINE_H

#include <memory>

#include <godot_cpp/classes/audio_stream.hpp>
#include <godot_cpp/classes/audio_stream_playback.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/string.hpp>

#include "dsp/engine_state.h"
#include "synth_module.h"
#include "synth_modules.h"
#include "synth_sequencer.h"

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

	// Graph editing. add_module() returns a typed handle (a SynthSequencer when
	// type is a sequencer); make_handle() returns one for an existing module
	// without adding it again.
	Ref<SynthModule> add_module(int id, int type);
	Ref<SynthModule> make_handle(int id, int type);

	// Typed factories: add a module of a specific kind and return its typed
	// handle (no type id, no cast). Each takes the caller-assigned unique id.
	Ref<SynthOscillator> add_oscillator(int id);
	Ref<SynthModule> add_noise(int id);
	Ref<SynthFilter> add_filter(int id);
	Ref<SynthADSR> add_adsr(int id);
	Ref<SynthLFO> add_lfo(int id);
	Ref<SynthVCA> add_vca(int id);
	Ref<SynthMixer> add_mixer(int id);
	Ref<SynthMidiTranspose> add_transpose(int id);
	Ref<SynthArpeggiator> add_arpeggiator(int id);
	Ref<SynthDelay> add_delay(int id);
	Ref<SynthReverb> add_reverb(int id);
	Ref<SynthModule> add_master_in(int id);
	Ref<SynthModule> add_master_out(int id);
	Ref<SynthModule> add_scope(int id);
	Ref<SynthModule> add_keyboard(int id);
	Ref<SynthSequencer> add_sequencer(int id);
	Ref<SynthModule> add_voices(int id);
	Ref<SynthModule> add_output(int id);

	void remove_module(int id);
	void connect_ports(int src_id, int src_port, int dst_id, int dst_port);
	void disconnect_ports(int src_id, int src_port, int dst_id, int dst_port);
	void clear_patch();

	// Performance + globals.
	void note_on(int midi, float velocity);
	void note_off(int midi);
	void set_global(int id, float value);

	// Global sequencer transport + master mute. Per-sequencer settings (bpm,
	// gate, swing, steps) live on the SynthSequencer handle from add_module().
	void seq_play(bool playing);
	void seq_enable(bool enabled);

	// Drain audio-thread events on the main thread, emitting "sequencer_step".
	// Call once per frame (from _process).
	void poll_events();

	// Latest oscilloscope samples (the most recent window captured by a Scope
	// module), oldest-first. Empty-ish (zeros) if there's no Scope in the patch.
	PackedFloat32Array get_scope() const;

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
