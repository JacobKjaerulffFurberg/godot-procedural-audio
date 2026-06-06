#include "synth_module.h"

#include <godot_cpp/core/class_db.hpp>

#include "dsp/graph_module.h"

using namespace godot;

void SynthModule::_bind_methods() {
	ClassDB::bind_method(D_METHOD("get_id"), &SynthModule::get_id);
	ClassDB::bind_method(D_METHOD("get_module_type"), &SynthModule::get_module_type);
	ClassDB::bind_method(D_METHOD("set_param", "name", "value"), &SynthModule::set_param);
	ClassDB::bind_method(D_METHOD("get_param_names"), &SynthModule::get_param_names);
}

void SynthModule::push(const synth::Command &cmd) {
	if (state) {
		state->commands.push(cmd);
	}
}

void SynthModule::set_indexed(int index, float value) {
	synth::Command c;
	c.type = synth::Command::SET_PARAM;
	c.a = static_cast<uint32_t>(id);
	c.b = static_cast<uint32_t>(index);
	c.value = value;
	push(c);
}

void SynthModule::set_param(const StringName &name, double value) {
	const char *const *names = nullptr;
	const int n = synth::module_param_names(type, names);
	int idx = -1;
	for (int i = 0; i < n; ++i) {
		if (name == StringName(names[i])) {
			idx = i;
			break;
		}
	}
	if (idx < 0) {
		return;
	}
	synth::Command c;
	c.type = synth::Command::SET_PARAM;
	c.a = static_cast<uint32_t>(id);
	c.b = static_cast<uint32_t>(idx);
	c.value = static_cast<float>(value);
	push(c);
}

PackedStringArray SynthModule::get_param_names() const {
	PackedStringArray out;
	const char *const *names = nullptr;
	const int n = synth::module_param_names(type, names);
	for (int i = 0; i < n; ++i) {
		out.push_back(String(names[i]));
	}
	return out;
}
