#include "synth_module.h"

#include <godot_cpp/core/class_db.hpp>

#include "dsp/graph_module.h"

using namespace godot;

void SynthModule::_bind_methods() {
	ClassDB::bind_method(D_METHOD("get_id"), &SynthModule::get_id);
	ClassDB::bind_method(D_METHOD("get_module_type"), &SynthModule::get_module_type);
	ClassDB::bind_method(D_METHOD("set_param", "name", "value"), &SynthModule::set_param);
	ClassDB::bind_method(D_METHOD("get_param_names"), &SynthModule::get_param_names);
	ClassDB::bind_method(D_METHOD("connect_to", "dest", "from_port", "to_port"),
			&SynthModule::connect_to, DEFVAL(Variant(0)), DEFVAL(Variant(0)));
	ClassDB::bind_method(D_METHOD("disconnect_from", "dest", "from_port", "to_port"),
			&SynthModule::disconnect_from, DEFVAL(Variant(0)), DEFVAL(Variant(0)));
	ClassDB::bind_method(D_METHOD("get_input_names"), &SynthModule::get_input_names);
	ClassDB::bind_method(D_METHOD("get_output_names"), &SynthModule::get_output_names);

	BIND_ENUM_CONSTANT(OUT);
	BIND_ENUM_CONSTANT(IN);
	BIND_ENUM_CONSTANT(PITCH);
	BIND_ENUM_CONSTANT(GATE);
	BIND_ENUM_CONSTANT(VEL);
	BIND_ENUM_CONSTANT(CUTOFF);
	BIND_ENUM_CONSTANT(FM);
	BIND_ENUM_CONSTANT(CV);
	BIND_ENUM_CONSTANT(A);
	BIND_ENUM_CONSTANT(B);
	BIND_ENUM_CONSTANT(C);
	BIND_ENUM_CONSTANT(D);
	BIND_ENUM_CONSTANT(LEFT);
	BIND_ENUM_CONSTANT(RIGHT);
}

int SynthModule::resolve_port(int module_type, bool is_input, const Variant &port) const {
	if (port.get_type() == Variant::INT) {
		return static_cast<int>(port);
	}
	if (port.get_type() == Variant::STRING || port.get_type() == Variant::STRING_NAME) {
		const StringName want = port;
		const char *const *names = nullptr;
		const int n = synth::module_port_names(module_type, is_input, names);
		for (int i = 0; i < n; ++i) {
			if (want == StringName(names[i])) {
				return i;
			}
		}
	}
	return -1;
}

Ref<SynthModule> SynthModule::connect_to(const Ref<SynthModule> &dest, const Variant &from_port, const Variant &to_port) {
	if (dest.is_null()) {
		return dest;
	}
	const int sp = resolve_port(type, false, from_port);
	const int dp = resolve_port(dest->type, true, to_port);
	if (sp < 0 || dp < 0) {
		ERR_PRINT("SynthModule.connect_to: unknown port (check get_output_names()/get_input_names()).");
		return dest;
	}
	synth::Command c;
	c.type = synth::Command::CONNECT;
	c.a = static_cast<uint32_t>(id);
	c.b = static_cast<uint32_t>(sp);
	c.c = static_cast<uint32_t>(dest->id);
	c.d = static_cast<uint32_t>(dp);
	push(c);
	return dest;
}

Ref<SynthModule> SynthModule::disconnect_from(const Ref<SynthModule> &dest, const Variant &from_port, const Variant &to_port) {
	if (dest.is_null()) {
		return dest;
	}
	const int sp = resolve_port(type, false, from_port);
	const int dp = resolve_port(dest->type, true, to_port);
	if (sp < 0 || dp < 0) {
		ERR_PRINT("SynthModule.disconnect_from: unknown port.");
		return dest;
	}
	synth::Command c;
	c.type = synth::Command::DISCONNECT;
	c.a = static_cast<uint32_t>(id);
	c.b = static_cast<uint32_t>(sp);
	c.c = static_cast<uint32_t>(dest->id);
	c.d = static_cast<uint32_t>(dp);
	push(c);
	return dest;
}

PackedStringArray SynthModule::get_input_names() const {
	PackedStringArray out;
	const char *const *names = nullptr;
	const int n = synth::module_port_names(type, true, names);
	for (int i = 0; i < n; ++i) {
		out.push_back(String(names[i]));
	}
	return out;
}

PackedStringArray SynthModule::get_output_names() const {
	PackedStringArray out;
	const char *const *names = nullptr;
	const int n = synth::module_port_names(type, false, names);
	for (int i = 0; i < n; ++i) {
		out.push_back(String(names[i]));
	}
	return out;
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
