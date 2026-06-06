#include "synth_engine.h"

#include <godot_cpp/core/class_db.hpp>

#include "synth_playback.h"

using namespace godot;

void SynthEngine::_bind_methods() {
	ClassDB::bind_method(D_METHOD("note_on", "midi", "velocity"), &SynthEngine::note_on, DEFVAL(1.0));
	ClassDB::bind_method(D_METHOD("note_off", "midi"), &SynthEngine::note_off);
	ClassDB::bind_method(D_METHOD("set_param", "id", "value"), &SynthEngine::set_param);
	ClassDB::bind_method(D_METHOD("set_gain", "linear"), &SynthEngine::set_gain);
	ClassDB::bind_method(D_METHOD("set_waveform", "waveform"), &SynthEngine::set_waveform);
	ClassDB::bind_method(D_METHOD("version"), &SynthEngine::version);

	BIND_ENUM_CONSTANT(SINE);
	BIND_ENUM_CONSTANT(SAW);
	BIND_ENUM_CONSTANT(SQUARE);
}

SynthEngine::SynthEngine() {
	state = std::make_shared<synth::EngineState>();
}

SynthEngine::~SynthEngine() {
}

void SynthEngine::note_on(int p_midi, float p_velocity) {
	synth::Command cmd;
	cmd.type = synth::Command::NOTE_ON;
	cmd.target = static_cast<uint32_t>(p_midi);
	cmd.value = p_velocity;
	state->commands.push(cmd);
}

void SynthEngine::note_off(int p_midi) {
	synth::Command cmd;
	cmd.type = synth::Command::NOTE_OFF;
	cmd.target = static_cast<uint32_t>(p_midi);
	state->commands.push(cmd);
}

void SynthEngine::set_param(int p_id, float p_value) {
	synth::Command cmd;
	cmd.type = synth::Command::SET_PARAM;
	cmd.target = static_cast<uint32_t>(p_id);
	cmd.value = p_value;
	state->commands.push(cmd);
}

void SynthEngine::set_gain(float p_linear) {
	synth::Command cmd;
	cmd.type = synth::Command::SET_GAIN;
	cmd.value = p_linear;
	state->commands.push(cmd);
}

void SynthEngine::set_waveform(int p_waveform) {
	synth::Command cmd;
	cmd.type = synth::Command::SET_WAVEFORM;
	cmd.value = static_cast<float>(p_waveform);
	state->commands.push(cmd);
}

String SynthEngine::version() const {
	return "SynthEngine native module loaded (godot-cpp 4.5)";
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
