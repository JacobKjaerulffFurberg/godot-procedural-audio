#ifndef SYNTH_MODULE_H
#define SYNTH_MODULE_H

#include <memory>

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include "dsp/engine_state.h"

namespace godot {

// A lightweight, typed handle to one module in a SynthEngine patch. Returned by
// SynthEngine.add_module(). Setters forward to the audio thread via the shared
// command queue. Use set_param() with the names from get_param_names().
class SynthModule : public RefCounted {
	GDCLASS(SynthModule, RefCounted)

protected:
	static void _bind_methods();

	std::shared_ptr<synth::EngineState> state;
	int id = 0;
	int type = 0;

	void push(const synth::Command &cmd);
	// Set parameter [index] of this module (used by the typed subclasses).
	void set_indexed(int index, float value);

public:
	// Called by SynthEngine right after construction.
	void _setup(const std::shared_ptr<synth::EngineState> &p_state, int p_id, int p_type) {
		state = p_state;
		id = p_id;
		type = p_type;
	}

	int get_id() const { return id; }
	int get_module_type() const { return type; }

	void set_param(const StringName &name, double value);
	PackedStringArray get_param_names() const;
};

} // namespace godot

// Helpers for the typed module handles (SynthOscillator, SynthFilter, ...).
// Each declares a cached value plus a setter (caches + forwards to the audio
// thread by parameter index) and a getter, exposed as a Godot property.
#define SYNTH_FLOAT_PARAM(pname, pindex, pdef)                          \
public:                                                                 \
	void set_##pname(double v) {                                        \
		_##pname = static_cast<float>(v);                              \
		set_indexed(pindex, static_cast<float>(v));                    \
	}                                                                   \
	double get_##pname() const { return _##pname; }                     \
                                                                        \
private:                                                                \
	float _##pname = pdef;                                              \
                                                                        \
public:

#define SYNTH_INT_PARAM(pname, pindex, pdef)                            \
public:                                                                 \
	void set_##pname(int v) {                                           \
		_##pname = v;                                                   \
		set_indexed(pindex, static_cast<float>(v));                    \
	}                                                                   \
	int get_##pname() const { return _##pname; }                        \
                                                                        \
private:                                                                \
	int _##pname = pdef;                                                \
                                                                        \
public:

#define SYNTH_BIND_FLOAT(klass, pname)                                                       \
	ClassDB::bind_method(D_METHOD("set_" #pname, "value"), &klass::set_##pname);             \
	ClassDB::bind_method(D_METHOD("get_" #pname), &klass::get_##pname);                      \
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, #pname), "set_" #pname, "get_" #pname);

#define SYNTH_BIND_INT(klass, pname)                                                         \
	ClassDB::bind_method(D_METHOD("set_" #pname, "value"), &klass::set_##pname);             \
	ClassDB::bind_method(D_METHOD("get_" #pname), &klass::get_##pname);                      \
	ADD_PROPERTY(PropertyInfo(Variant::INT, #pname), "set_" #pname, "get_" #pname);

#endif // SYNTH_MODULE_H
