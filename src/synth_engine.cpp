#include "synth_engine.h"

#include <godot_cpp/core/class_db.hpp>

#include "dsp/graph_module.h"
#include "synth_modules.h"
#include "synth_playback.h"
#include "synth_sequencer.h"

using namespace godot;

template <class T>
static Ref<T> make_typed(const std::shared_ptr<synth::EngineState> &st, int id, int type) {
	Ref<T> r;
	r.instantiate();
	r->_setup(st, id, type);
	return r;
}

void SynthEngine::_bind_methods() {
	ClassDB::bind_method(D_METHOD("add_module", "id", "type"), &SynthEngine::add_module);
	ClassDB::bind_method(D_METHOD("make_handle", "id", "type"), &SynthEngine::make_handle);
	ClassDB::bind_method(D_METHOD("add_oscillator", "id"), &SynthEngine::add_oscillator, DEFVAL(-1));
	ClassDB::bind_method(D_METHOD("add_noise", "id"), &SynthEngine::add_noise, DEFVAL(-1));
	ClassDB::bind_method(D_METHOD("add_filter", "id"), &SynthEngine::add_filter, DEFVAL(-1));
	ClassDB::bind_method(D_METHOD("add_adsr", "id"), &SynthEngine::add_adsr, DEFVAL(-1));
	ClassDB::bind_method(D_METHOD("add_lfo", "id"), &SynthEngine::add_lfo, DEFVAL(-1));
	ClassDB::bind_method(D_METHOD("add_vca", "id"), &SynthEngine::add_vca, DEFVAL(-1));
	ClassDB::bind_method(D_METHOD("add_mixer", "id"), &SynthEngine::add_mixer, DEFVAL(-1));
	ClassDB::bind_method(D_METHOD("add_transpose", "id"), &SynthEngine::add_transpose, DEFVAL(-1));
	ClassDB::bind_method(D_METHOD("add_arpeggiator", "id"), &SynthEngine::add_arpeggiator, DEFVAL(-1));
	ClassDB::bind_method(D_METHOD("add_delay", "id"), &SynthEngine::add_delay, DEFVAL(-1));
	ClassDB::bind_method(D_METHOD("add_reverb", "id"), &SynthEngine::add_reverb, DEFVAL(-1));
	ClassDB::bind_method(D_METHOD("add_bitcrusher", "id", "master"), &SynthEngine::add_bitcrusher, DEFVAL(-1), DEFVAL(false));
	ClassDB::bind_method(D_METHOD("add_drive", "id", "master"), &SynthEngine::add_drive, DEFVAL(-1), DEFVAL(false));
	ClassDB::bind_method(D_METHOD("add_ringmod", "id", "master"), &SynthEngine::add_ringmod, DEFVAL(-1), DEFVAL(false));
	ClassDB::bind_method(D_METHOD("add_chorus", "id", "master"), &SynthEngine::add_chorus, DEFVAL(-1), DEFVAL(false));
	ClassDB::bind_method(D_METHOD("add_samplehold", "id"), &SynthEngine::add_samplehold, DEFVAL(-1));
	ClassDB::bind_method(D_METHOD("add_pluck", "id"), &SynthEngine::add_pluck, DEFVAL(-1));
	ClassDB::bind_method(D_METHOD("add_input", "id"), &SynthEngine::add_input, DEFVAL(-1));
	ClassDB::bind_method(D_METHOD("add_drum", "id"), &SynthEngine::add_drum, DEFVAL(-1));
	ClassDB::bind_method(D_METHOD("add_pan", "id"), &SynthEngine::add_pan, DEFVAL(-1));
	ClassDB::bind_method(D_METHOD("add_master_in", "id"), &SynthEngine::add_master_in, DEFVAL(-1));
	ClassDB::bind_method(D_METHOD("add_master_out", "id"), &SynthEngine::add_master_out, DEFVAL(-1));
	ClassDB::bind_method(D_METHOD("add_scope", "id"), &SynthEngine::add_scope, DEFVAL(-1));
	ClassDB::bind_method(D_METHOD("add_keyboard", "id"), &SynthEngine::add_keyboard, DEFVAL(-1));
	ClassDB::bind_method(D_METHOD("add_sequencer", "id"), &SynthEngine::add_sequencer, DEFVAL(-1));
	ClassDB::bind_method(D_METHOD("add_voices", "id"), &SynthEngine::add_voices, DEFVAL(-1));
	ClassDB::bind_method(D_METHOD("add_output", "id"), &SynthEngine::add_output, DEFVAL(-1));
	ClassDB::bind_method(D_METHOD("remove_module", "id"), &SynthEngine::remove_module);
	ClassDB::bind_method(D_METHOD("connect_ports", "src_id", "src_port", "dst_id", "dst_port"), &SynthEngine::connect_ports);
	ClassDB::bind_method(D_METHOD("disconnect_ports", "src_id", "src_port", "dst_id", "dst_port"), &SynthEngine::disconnect_ports);
	ClassDB::bind_method(D_METHOD("clear_patch"), &SynthEngine::clear_patch);
	ClassDB::bind_method(D_METHOD("note_on", "midi", "velocity"), &SynthEngine::note_on, DEFVAL(1.0));
	ClassDB::bind_method(D_METHOD("note_off", "midi"), &SynthEngine::note_off);
	ClassDB::bind_method(D_METHOD("set_global", "id", "value"), &SynthEngine::set_global);
	ClassDB::bind_method(D_METHOD("set_voice_count", "count"), &SynthEngine::set_voice_count);
	ClassDB::bind_method(D_METHOD("seq_play", "playing"), &SynthEngine::seq_play);
	ClassDB::bind_method(D_METHOD("seq_enable", "enabled"), &SynthEngine::seq_enable);
	ClassDB::bind_method(D_METHOD("poll_events"), &SynthEngine::poll_events);
	ClassDB::bind_method(D_METHOD("get_scope"), &SynthEngine::get_scope);
	ClassDB::bind_method(D_METHOD("version"), &SynthEngine::version);

	ADD_SIGNAL(MethodInfo("sequencer_step",
			PropertyInfo(Variant::INT, "seq_id"),
			PropertyInfo(Variant::INT, "step"),
			PropertyInfo(Variant::INT, "note")));
}

void SynthEngine::poll_events() {
	synth::Event ev;
	while (state->events.pop(ev)) {
		if (ev.type == synth::Event::SEQ_STEP) {
			emit_signal("sequencer_step", static_cast<int>(ev.seq_id),
					static_cast<int>(ev.step), static_cast<int>(ev.note));
		}
	}
}

PackedFloat32Array SynthEngine::get_scope() const {
	const int N = 512;
	PackedFloat32Array out;
	out.resize(N);
	const uint32_t w = state->scope.write.load(std::memory_order_relaxed);
	const uint32_t start = w - static_cast<uint32_t>(N);
	for (int i = 0; i < N; ++i) {
		out.set(i, state->scope.buf[(start + static_cast<uint32_t>(i)) & (synth::ScopeRing::SIZE - 1)]);
	}
	return out;
}

SynthEngine::SynthEngine() {
	state = std::make_shared<synth::EngineState>();
}

SynthEngine::~SynthEngine() {
}

void SynthEngine::push(const synth::Command &cmd) {
	// The queue is drained every audio block, so it only fills if a huge patch is
	// built in a single frame faster than the audio thread consumes it. Surface
	// that instead of silently dropping the change (which would desync the patch).
	if (!state->commands.push(cmd)) {
		static bool warned = false;
		if (!warned) {
			warned = true;
			WARN_PRINT("Procedural Audio: command queue full; a patch change was dropped. Build very large patches across a few frames.");
		}
	}
}

int SynthEngine::use_id(int id) {
	if (id < 0) {
		return static_cast<int>(id_counter++);
	}
	if (static_cast<uint32_t>(id) >= id_counter) {
		id_counter = static_cast<uint32_t>(id) + 1;
	}
	return id;
}

Ref<SynthModule> SynthEngine::add_module(int id, int type) {
	id = use_id(id);
	synth::Command c;
	c.type = synth::Command::ADD_MODULE;
	c.a = static_cast<uint32_t>(id);
	c.b = static_cast<uint32_t>(type);
	push(c);
	return make_handle(id, type);
}

Ref<SynthModule> SynthEngine::make_handle(int id, int type) {
	switch (type) {
		case synth::MOD_OSC: return make_typed<SynthOscillator>(state, id, type);
		case synth::MOD_FILTER: return make_typed<SynthFilter>(state, id, type);
		case synth::MOD_ADSR: return make_typed<SynthADSR>(state, id, type);
		case synth::MOD_LFO: return make_typed<SynthLFO>(state, id, type);
		case synth::MOD_VCA: return make_typed<SynthVCA>(state, id, type);
		case synth::MOD_MIXER: return make_typed<SynthMixer>(state, id, type);
		case synth::MOD_MIDI_TRANSPOSE: return make_typed<SynthMidiTranspose>(state, id, type);
		case synth::MOD_MIDI_ARP: return make_typed<SynthArpeggiator>(state, id, type);
		case synth::MOD_DELAY: return make_typed<SynthDelay>(state, id, type);
		case synth::MOD_REVERB: return make_typed<SynthReverb>(state, id, type);
		case synth::MOD_SEQUENCER: return make_typed<SynthSequencer>(state, id, type);
		case synth::MOD_NOISE: return make_typed<SynthNoise>(state, id, type);
		case synth::MOD_BITCRUSHER: return make_typed<SynthBitcrusher>(state, id, type);
		case synth::MOD_DRIVE: return make_typed<SynthDrive>(state, id, type);
		case synth::MOD_RINGMOD: return make_typed<SynthRingMod>(state, id, type);
		case synth::MOD_SAMPLEHOLD: return make_typed<SynthSampleHold>(state, id, type);
		case synth::MOD_PLUCK: return make_typed<SynthPluck>(state, id, type);
		case synth::MOD_INPUT: return make_typed<SynthInput>(state, id, type);
		case synth::MOD_DRUM: return make_typed<SynthDrum>(state, id, type);
		case synth::MOD_CHORUS: return make_typed<SynthChorus>(state, id, type);
		case synth::MOD_PAN: return make_typed<SynthPan>(state, id, type);
		default: return make_typed<SynthModule>(state, id, type);
	}
}

// --- Typed factories --------------------------------------------------------
// Each pushes ADD_MODULE then returns the typed handle.
#define SYNTH_FACTORY(method, RetType, MOD)                            \
	Ref<RetType> SynthEngine::method(int id) {                         \
		id = use_id(id);                                               \
		synth::Command c;                                              \
		c.type = synth::Command::ADD_MODULE;                          \
		c.a = static_cast<uint32_t>(id);                              \
		c.b = static_cast<uint32_t>(MOD);                             \
		push(c);                                                       \
		return make_typed<RetType>(state, id, MOD);                   \
	}

SYNTH_FACTORY(add_oscillator, SynthOscillator, synth::MOD_OSC)
SYNTH_FACTORY(add_noise, SynthNoise, synth::MOD_NOISE)
SYNTH_FACTORY(add_filter, SynthFilter, synth::MOD_FILTER)
SYNTH_FACTORY(add_adsr, SynthADSR, synth::MOD_ADSR)
SYNTH_FACTORY(add_lfo, SynthLFO, synth::MOD_LFO)
SYNTH_FACTORY(add_vca, SynthVCA, synth::MOD_VCA)
SYNTH_FACTORY(add_mixer, SynthMixer, synth::MOD_MIXER)
SYNTH_FACTORY(add_transpose, SynthMidiTranspose, synth::MOD_MIDI_TRANSPOSE)
SYNTH_FACTORY(add_arpeggiator, SynthArpeggiator, synth::MOD_MIDI_ARP)
SYNTH_FACTORY(add_delay, SynthDelay, synth::MOD_DELAY)
SYNTH_FACTORY(add_reverb, SynthReverb, synth::MOD_REVERB)
SYNTH_FACTORY(add_samplehold, SynthSampleHold, synth::MOD_SAMPLEHOLD)
SYNTH_FACTORY(add_pluck, SynthPluck, synth::MOD_PLUCK)
SYNTH_FACTORY(add_input, SynthInput, synth::MOD_INPUT)
SYNTH_FACTORY(add_drum, SynthDrum, synth::MOD_DRUM)
SYNTH_FACTORY(add_pan, SynthPan, synth::MOD_PAN)
SYNTH_FACTORY(add_master_in, SynthModule, synth::MOD_MASTER_IN)
SYNTH_FACTORY(add_master_out, SynthModule, synth::MOD_MASTER_OUT)
SYNTH_FACTORY(add_scope, SynthModule, synth::MOD_SCOPE)
SYNTH_FACTORY(add_keyboard, SynthModule, synth::MOD_KEYBOARD)
SYNTH_FACTORY(add_sequencer, SynthSequencer, synth::MOD_SEQUENCER)
SYNTH_FACTORY(add_voices, SynthModule, synth::MOD_VOICES)
SYNTH_FACTORY(add_output, SynthModule, synth::MOD_OUTPUT)

#undef SYNTH_FACTORY

// Dual-domain insert FX: same as SYNTH_FACTORY but with a master flag (cmd.c)
// routing the module into the master graph instead of the per-voice graph.
#define SYNTH_FX_FACTORY(method, RetType, MOD)                         \
	Ref<RetType> SynthEngine::method(int id, bool master) {            \
		id = use_id(id);                                               \
		synth::Command c;                                              \
		c.type = synth::Command::ADD_MODULE;                          \
		c.a = static_cast<uint32_t>(id);                              \
		c.b = static_cast<uint32_t>(MOD);                             \
		c.c = master ? 1u : 0u;                                        \
		push(c);                                                       \
		return make_typed<RetType>(state, id, MOD);                   \
	}

SYNTH_FX_FACTORY(add_bitcrusher, SynthBitcrusher, synth::MOD_BITCRUSHER)
SYNTH_FX_FACTORY(add_drive, SynthDrive, synth::MOD_DRIVE)
SYNTH_FX_FACTORY(add_ringmod, SynthRingMod, synth::MOD_RINGMOD)
SYNTH_FX_FACTORY(add_chorus, SynthChorus, synth::MOD_CHORUS)

#undef SYNTH_FX_FACTORY

void SynthEngine::remove_module(int id) {
	synth::Command c;
	c.type = synth::Command::REMOVE_MODULE;
	c.a = static_cast<uint32_t>(id);
	push(c);
}

void SynthEngine::connect_ports(int src_id, int src_port, int dst_id, int dst_port) {
	synth::Command c;
	c.type = synth::Command::CONNECT;
	c.a = static_cast<uint32_t>(src_id);
	c.b = static_cast<uint32_t>(src_port);
	c.c = static_cast<uint32_t>(dst_id);
	c.d = static_cast<uint32_t>(dst_port);
	push(c);
}

void SynthEngine::disconnect_ports(int src_id, int src_port, int dst_id, int dst_port) {
	synth::Command c;
	c.type = synth::Command::DISCONNECT;
	c.a = static_cast<uint32_t>(src_id);
	c.b = static_cast<uint32_t>(src_port);
	c.c = static_cast<uint32_t>(dst_id);
	c.d = static_cast<uint32_t>(dst_port);
	push(c);
}

void SynthEngine::clear_patch() {
	synth::Command c;
	c.type = synth::Command::CLEAR_PATCH;
	push(c);
}

void SynthEngine::note_on(int midi, float velocity) {
	synth::Command c;
	c.type = synth::Command::NOTE_ON;
	c.a = static_cast<uint32_t>(midi);
	c.value = velocity;
	push(c);
}

void SynthEngine::note_off(int midi) {
	synth::Command c;
	c.type = synth::Command::NOTE_OFF;
	c.a = static_cast<uint32_t>(midi);
	push(c);
}

void SynthEngine::set_global(int id, float value) {
	synth::Command c;
	c.type = synth::Command::SET_GLOBAL;
	c.a = static_cast<uint32_t>(id);
	c.value = value;
	push(c);
}

void SynthEngine::set_voice_count(int count) {
	synth::Command c;
	c.type = synth::Command::SET_VOICES;
	c.a = static_cast<uint32_t>(count < 1 ? 1 : (count > 32 ? 32 : count));
	push(c);
}

void SynthEngine::seq_play(bool playing) {
	synth::Command c;
	c.type = synth::Command::SEQ_PLAY;
	c.value = playing ? 1.0f : 0.0f;
	push(c);
}

void SynthEngine::seq_enable(bool enabled) {
	synth::Command c;
	c.type = synth::Command::SEQ_ENABLE;
	c.value = enabled ? 1.0f : 0.0f;
	push(c);
}

String SynthEngine::version() const {
	return "SynthEngine modular graph engine (godot-cpp 4.5)";
}

Ref<AudioStreamPlayback> SynthEngine::_instantiate_playback() const {
	Ref<SynthPlayback> playback;
	playback.instantiate();
	playback->set_state(state);
	return playback;
}

String SynthEngine::_get_stream_name() const {
	return "SynthEngine";
}
