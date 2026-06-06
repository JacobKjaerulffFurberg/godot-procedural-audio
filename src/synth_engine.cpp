#include "synth_engine.h"

#include <godot_cpp/core/class_db.hpp>

#include "synth_playback.h"

using namespace godot;

void SynthEngine::_bind_methods() {
	ClassDB::bind_method(D_METHOD("add_module", "id", "type"), &SynthEngine::add_module);
	ClassDB::bind_method(D_METHOD("remove_module", "id"), &SynthEngine::remove_module);
	ClassDB::bind_method(D_METHOD("connect_ports", "src_id", "src_port", "dst_id", "dst_port"), &SynthEngine::connect_ports);
	ClassDB::bind_method(D_METHOD("disconnect_ports", "src_id", "src_port", "dst_id", "dst_port"), &SynthEngine::disconnect_ports);
	ClassDB::bind_method(D_METHOD("set_module_param", "id", "param_index", "value"), &SynthEngine::set_module_param);
	ClassDB::bind_method(D_METHOD("clear_patch"), &SynthEngine::clear_patch);
	ClassDB::bind_method(D_METHOD("note_on", "midi", "velocity"), &SynthEngine::note_on, DEFVAL(1.0));
	ClassDB::bind_method(D_METHOD("note_off", "midi"), &SynthEngine::note_off);
	ClassDB::bind_method(D_METHOD("set_global", "id", "value"), &SynthEngine::set_global);
	ClassDB::bind_method(D_METHOD("seq_play", "playing"), &SynthEngine::seq_play);
	ClassDB::bind_method(D_METHOD("seq_set_bpm", "seq_id", "bpm"), &SynthEngine::seq_set_bpm);
	ClassDB::bind_method(D_METHOD("seq_set_gate", "seq_id", "gate"), &SynthEngine::seq_set_gate);
	ClassDB::bind_method(D_METHOD("seq_set_swing", "seq_id", "swing"), &SynthEngine::seq_set_swing);
	ClassDB::bind_method(D_METHOD("seq_set_step", "seq_id", "index", "on", "note"), &SynthEngine::seq_set_step);
	ClassDB::bind_method(D_METHOD("seq_enable", "enabled"), &SynthEngine::seq_enable);
	ClassDB::bind_method(D_METHOD("poll_events"), &SynthEngine::poll_events);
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

SynthEngine::SynthEngine() {
	state = std::make_shared<synth::EngineState>();
}

SynthEngine::~SynthEngine() {
}

void SynthEngine::push(const synth::Command &cmd) {
	state->commands.push(cmd);
}

void SynthEngine::add_module(int id, int type) {
	synth::Command c;
	c.type = synth::Command::ADD_MODULE;
	c.a = static_cast<uint32_t>(id);
	c.b = static_cast<uint32_t>(type);
	push(c);
}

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

void SynthEngine::set_module_param(int id, int param_index, float value) {
	synth::Command c;
	c.type = synth::Command::SET_PARAM;
	c.a = static_cast<uint32_t>(id);
	c.b = static_cast<uint32_t>(param_index);
	c.value = value;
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

void SynthEngine::seq_play(bool playing) {
	synth::Command c;
	c.type = synth::Command::SEQ_PLAY;
	c.value = playing ? 1.0f : 0.0f;
	push(c);
}

void SynthEngine::seq_set_bpm(int seq_id, float bpm) {
	synth::Command c;
	c.type = synth::Command::SEQ_BPM;
	c.a = static_cast<uint32_t>(seq_id);
	c.value = bpm;
	push(c);
}

void SynthEngine::seq_set_gate(int seq_id, float gate) {
	synth::Command c;
	c.type = synth::Command::SEQ_GATE;
	c.a = static_cast<uint32_t>(seq_id);
	c.value = gate;
	push(c);
}

void SynthEngine::seq_set_swing(int seq_id, float swing) {
	synth::Command c;
	c.type = synth::Command::SEQ_SWING;
	c.a = static_cast<uint32_t>(seq_id);
	c.value = swing;
	push(c);
}

void SynthEngine::seq_set_step(int seq_id, int index, bool on, int note) {
	synth::Command c;
	c.type = synth::Command::SEQ_STEP;
	c.a = static_cast<uint32_t>(seq_id);
	c.b = static_cast<uint32_t>(index);
	c.c = on ? 1u : 0u;
	c.value = static_cast<float>(note);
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
