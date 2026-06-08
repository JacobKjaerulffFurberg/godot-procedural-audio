#include "synth_modules.h"

#include <godot_cpp/core/class_db.hpp>

using namespace godot;

void SynthOscillator::_bind_methods() {
	SYNTH_BIND_INT(SynthOscillator, waveform);
	SYNTH_BIND_FLOAT(SynthOscillator, tune);
	SYNTH_BIND_FLOAT(SynthOscillator, fm_amount);
	SYNTH_BIND_FLOAT(SynthOscillator, pulse_width);
	SYNTH_BIND_FLOAT(SynthOscillator, detune);
}

void SynthFilter::_bind_methods() {
	SYNTH_BIND_FLOAT(SynthFilter, cutoff);
	SYNTH_BIND_FLOAT(SynthFilter, resonance);
	SYNTH_BIND_FLOAT(SynthFilter, mod_octaves);
	SYNTH_BIND_INT(SynthFilter, mode);
}

void SynthNoise::_bind_methods() {
	SYNTH_BIND_INT(SynthNoise, color);
}

void SynthADSR::_bind_methods() {
	SYNTH_BIND_FLOAT(SynthADSR, delay);
	SYNTH_BIND_FLOAT(SynthADSR, attack);
	SYNTH_BIND_FLOAT(SynthADSR, hold);
	SYNTH_BIND_FLOAT(SynthADSR, decay);
	SYNTH_BIND_FLOAT(SynthADSR, sustain);
	SYNTH_BIND_FLOAT(SynthADSR, release);
}

void SynthLFO::_bind_methods() {
	SYNTH_BIND_FLOAT(SynthLFO, rate);
	SYNTH_BIND_INT(SynthLFO, waveform);
}

void SynthVCA::_bind_methods() {
	SYNTH_BIND_FLOAT(SynthVCA, gain);
}

void SynthMixer::_bind_methods() {
	SYNTH_BIND_FLOAT(SynthMixer, a);
	SYNTH_BIND_FLOAT(SynthMixer, b);
	SYNTH_BIND_FLOAT(SynthMixer, c);
	SYNTH_BIND_FLOAT(SynthMixer, d);
}

void SynthMidiTranspose::_bind_methods() {
	SYNTH_BIND_INT(SynthMidiTranspose, semitones);
}

void SynthDelay::_bind_methods() {
	SYNTH_BIND_FLOAT(SynthDelay, time);
	SYNTH_BIND_FLOAT(SynthDelay, feedback);
	SYNTH_BIND_FLOAT(SynthDelay, mix);
}

void SynthReverb::_bind_methods() {
	SYNTH_BIND_FLOAT(SynthReverb, room);
	SYNTH_BIND_FLOAT(SynthReverb, damp);
	SYNTH_BIND_FLOAT(SynthReverb, mix);
}

void SynthArpeggiator::_bind_methods() {
	SYNTH_BIND_INT(SynthArpeggiator, division);
	SYNTH_BIND_INT(SynthArpeggiator, mode);
	SYNTH_BIND_INT(SynthArpeggiator, octaves);
	SYNTH_BIND_FLOAT(SynthArpeggiator, gate);
}

void SynthBitcrusher::_bind_methods() {
	SYNTH_BIND_FLOAT(SynthBitcrusher, bits);
	SYNTH_BIND_FLOAT(SynthBitcrusher, downsample);
	SYNTH_BIND_FLOAT(SynthBitcrusher, mix);
}

void SynthDrive::_bind_methods() {
	SYNTH_BIND_FLOAT(SynthDrive, drive);
	SYNTH_BIND_FLOAT(SynthDrive, mix);
}

void SynthRingMod::_bind_methods() {
	SYNTH_BIND_FLOAT(SynthRingMod, mix);
}

void SynthSampleHold::_bind_methods() {
	SYNTH_BIND_FLOAT(SynthSampleHold, rate);
}

void SynthPluck::_bind_methods() {
	SYNTH_BIND_FLOAT(SynthPluck, damping);
}

void SynthInput::_bind_methods() {
	SYNTH_BIND_FLOAT(SynthInput, value);
	SYNTH_BIND_FLOAT(SynthInput, smooth);
}

void SynthDrum::_bind_methods() {
	SYNTH_BIND_INT(SynthDrum, type);
	SYNTH_BIND_FLOAT(SynthDrum, tune);
	SYNTH_BIND_FLOAT(SynthDrum, decay);
}

void SynthChorus::_bind_methods() {
	SYNTH_BIND_FLOAT(SynthChorus, rate);
	SYNTH_BIND_FLOAT(SynthChorus, depth);
	SYNTH_BIND_FLOAT(SynthChorus, mix);
}

void SynthPan::_bind_methods() {
	SYNTH_BIND_FLOAT(SynthPan, pan);
}
