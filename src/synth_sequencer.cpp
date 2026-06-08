#include "synth_sequencer.h"

#include <godot_cpp/core/class_db.hpp>

using namespace godot;

void SynthSequencer::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_gate", "gate"), &SynthSequencer::set_gate);
	ClassDB::bind_method(D_METHOD("get_gate"), &SynthSequencer::get_gate);
	ClassDB::bind_method(D_METHOD("set_swing", "swing"), &SynthSequencer::set_swing);
	ClassDB::bind_method(D_METHOD("get_swing"), &SynthSequencer::get_swing);
	ClassDB::bind_method(D_METHOD("set_step", "index", "on", "note"), &SynthSequencer::set_step);
	ClassDB::bind_method(D_METHOD("set_length", "steps"), &SynthSequencer::set_length);
	ClassDB::bind_method(D_METHOD("fill_euclid", "pulses", "steps", "rotation", "note"),
			&SynthSequencer::fill_euclid, DEFVAL(0), DEFVAL(60));

	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "gate"), "set_gate", "get_gate");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "swing"), "set_swing", "get_swing");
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

void SynthSequencer::set_length(int steps) {
	if (steps < 1) {
		steps = 1;
	} else if (steps > 32) {
		steps = 32;
	}
	synth::Command c;
	c.type = synth::Command::SEQ_COUNT;
	c.a = static_cast<uint32_t>(id);
	c.b = static_cast<uint32_t>(steps);
	push(c);
}

void SynthSequencer::fill_euclid(int pulses, int steps, int rotation, int note) {
	if (steps < 1) {
		steps = 1;
	} else if (steps > 32) {
		steps = 32;
	}
	if (pulses < 0) {
		pulses = 0;
	} else if (pulses > steps) {
		pulses = steps;
	}
	// Bresenham/Euclidean spread: the canonical evenly-distributed rhythm.
	bool pat[32] = { false };
	int bucket = 0;
	for (int i = 0; i < steps; ++i) {
		bucket += pulses;
		if (bucket >= steps) {
			bucket -= steps;
			pat[i] = true;
		}
	}
	set_length(steps);
	for (int i = 0; i < steps; ++i) {
		const int src = ((i - rotation) % steps + steps) % steps;
		set_step(i, pat[src], note);
	}
}
