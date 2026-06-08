#ifndef SYNTH_ENGINE_H
#define SYNTH_ENGINE_H

#include <cstdint>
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
	// id defaults to -1 = auto-assign the next free id, so patch code needs no
	// hand-picked numbers. Pass an explicit id only when you need a stable one
	// (e.g. to match a saved patch).
	Ref<SynthOscillator> add_oscillator(int id = -1);
	Ref<SynthNoise> add_noise(int id = -1);
	Ref<SynthFilter> add_filter(int id = -1);
	Ref<SynthADSR> add_adsr(int id = -1);
	Ref<SynthLFO> add_lfo(int id = -1);
	Ref<SynthVCA> add_vca(int id = -1);
	Ref<SynthMixer> add_mixer(int id = -1);
	Ref<SynthMidiTranspose> add_transpose(int id = -1);
	Ref<SynthArpeggiator> add_arpeggiator(int id = -1);
	Ref<SynthDelay> add_delay(int id = -1);
	Ref<SynthReverb> add_reverb(int id = -1);
	// Insert FX with a [code]master[/code] flag: false = per-voice (shape one
	// sound), true = on the master bus (one instance over the whole mix).
	Ref<SynthBitcrusher> add_bitcrusher(int id = -1, bool master = false);
	Ref<SynthDrive> add_drive(int id = -1, bool master = false);
	Ref<SynthRingMod> add_ringmod(int id = -1, bool master = false);
	Ref<SynthChorus> add_chorus(int id = -1, bool master = false);
	Ref<SynthSampleHold> add_samplehold(int id = -1);
	Ref<SynthPluck> add_pluck(int id = -1);
	Ref<SynthInput> add_input(int id = -1);
	Ref<SynthDrum> add_drum(int id = -1);
	Ref<SynthPan> add_pan(int id = -1);
	Ref<SynthModule> add_master_in(int id = -1);
	Ref<SynthModule> add_master_out(int id = -1);
	Ref<SynthModule> add_scope(int id = -1);
	Ref<SynthModule> add_keyboard(int id = -1);
	Ref<SynthSequencer> add_sequencer(int id = -1);
	Ref<SynthModule> add_voices(int id = -1);
	Ref<SynthModule> add_output(int id = -1);

	void remove_module(int id);
	void connect_ports(int src_id, int src_port, int dst_id, int dst_port);
	void disconnect_ports(int src_id, int src_port, int dst_id, int dst_port);
	void clear_patch();

	// Performance + globals.
	void note_on(int midi, float velocity);
	void note_off(int midi);
	void set_global(int id, float value);

	// Set polyphony (1 = monophonic .. 32). Takes effect on the next audio block.
	void set_voice_count(int count);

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
	// Resolve a module id: -1 -> next auto id; otherwise keep the auto counter
	// ahead of any explicit id so the two schemes never collide.
	int use_id(int id);

	std::shared_ptr<synth::EngineState> state;
	uint32_t id_counter = 1;
};

} // namespace godot

#endif // SYNTH_ENGINE_H
