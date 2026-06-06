#include "synth_sequencer.h"

#include <godot_cpp/core/class_db.hpp>

using namespace godot;

void SynthSequencer::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_bpm", "bpm"), &SynthSequencer::set_bpm);
	ClassDB::bind_method(D_METHOD("get_bpm"), &SynthSequencer::get_bpm);
	ClassDB::bind_method(D_METHOD("set_gate", "gate"), &SynthSequencer::set_gate);
	ClassDB::bind_method(D_METHOD("get_gate"), &SynthSequencer::get_gate);
	ClassDB::bind_method(D_METHOD("set_swing", "swing"), &SynthSequencer::set_swing);
	ClassDB::bind_method(D_METHOD("get_swing"), &SynthSequencer::get_swing);
	ClassDB::bind_method(D_METHOD("set_step", "index", "on", "note"), &SynthSequencer::set_step);

	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "bpm"), "set_bpm", "get_bpm");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "gate"), "set_gate", "get_gate");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "swing"), "set_swing", "get_swing");
}

void SynthSequencer::set_bpm(double v) {
	bpm = static_cast<float>(v);
	synth::Command c;
	c.type = synth::Command::SEQ_BPM;
	c.a = static_cast<uint32_t>(id);
	c.value = bpm;
	push(c);
}

void SynthSequencer::set_gate(double v) {
	gate = static_cast<float>(v);
	synth::Command c;
	c.type = synth::Command::SEQ_GATE;
	c.a = static_cast<uint32_t>(id);
	c.value = gate;
	push(c);
}

void SynthSequencer::set_swing(double v) {
	swing = static_cast<float>(v);
	synth::Command c;
	c.type = synth::Command::SEQ_SWING;
	c.a = static_cast<uint32_t>(id);
	c.value = swing;
	push(c);
}

void SynthSequencer::set_step(int index, bool on, int note) {
	synth::Command c;
	c.type = synth::Command::SEQ_STEP;
	c.a = static_cast<uint32_t>(id);
	c.b = static_cast<uint32_t>(index);
	c.c = on ? 1u : 0u;
	c.value = static_cast<float>(note);
	push(c);
}
