#ifndef SYNTH_MODULES_HANDLES_H
#define SYNTH_MODULES_HANDLES_H

#include "synth_module.h"

// Typed handles, one per module type, with named properties. Returned by the
// SynthEngine factory methods (add_oscillator(), add_filter(), ...). Parameter
// indices match src/dsp/voice.h / modules.h.

namespace godot {

class SynthOscillator : public SynthModule {
	GDCLASS(SynthOscillator, SynthModule)
	SYNTH_INT_PARAM(waveform, 0, 1) // 0 sine, 1 saw, 2 square, 3 pulse
	SYNTH_FLOAT_PARAM(tune, 1, 0.0f) // semitones
	SYNTH_FLOAT_PARAM(fm_amount, 2, 0.0f) // Hz per unit of fm input
	SYNTH_FLOAT_PARAM(pulse_width, 3, 0.5f) // 0..1, used by waveform 3 (pulse)
	SYNTH_FLOAT_PARAM(detune, 4, 0.0f) // 0 = single osc; >0 = supersaw unison
protected:
	static void _bind_methods();
};

class SynthFilter : public SynthModule {
	GDCLASS(SynthFilter, SynthModule)
	SYNTH_FLOAT_PARAM(cutoff, 0, 2200.0f) // Hz
	SYNTH_FLOAT_PARAM(resonance, 1, 0.3f) // 0..1
	SYNTH_FLOAT_PARAM(mod_octaves, 2, 0.0f) // cutoff mod depth, octaves
	SYNTH_INT_PARAM(mode, 3, 0) // 0 low-pass, 1 high-pass, 2 band-pass, 3 notch
protected:
	static void _bind_methods();
};

class SynthNoise : public SynthModule {
	GDCLASS(SynthNoise, SynthModule)
	SYNTH_INT_PARAM(color, 0, 0) // 0 white, 1 pink, 2 brown
protected:
	static void _bind_methods();
};

class SynthADSR : public SynthModule {
	GDCLASS(SynthADSR, SynthModule)
	SYNTH_FLOAT_PARAM(delay, 0, 0.0f)
	SYNTH_FLOAT_PARAM(attack, 1, 0.005f)
	SYNTH_FLOAT_PARAM(hold, 2, 0.0f)
	SYNTH_FLOAT_PARAM(decay, 3, 0.15f)
	SYNTH_FLOAT_PARAM(sustain, 4, 0.75f)
	SYNTH_FLOAT_PARAM(release, 5, 0.3f)
protected:
	static void _bind_methods();
};

class SynthLFO : public SynthModule {
	GDCLASS(SynthLFO, SynthModule)
	SYNTH_FLOAT_PARAM(rate, 0, 5.0f) // Hz
	SYNTH_INT_PARAM(waveform, 1, 0) // 0 sine, 1 triangle, 2 saw, 3 square
protected:
	static void _bind_methods();
};

class SynthVCA : public SynthModule {
	GDCLASS(SynthVCA, SynthModule)
	SYNTH_FLOAT_PARAM(gain, 0, 1.0f)
protected:
	static void _bind_methods();
};

class SynthMixer : public SynthModule {
	GDCLASS(SynthMixer, SynthModule)
	SYNTH_FLOAT_PARAM(a, 0, 1.0f)
	SYNTH_FLOAT_PARAM(b, 1, 1.0f)
	SYNTH_FLOAT_PARAM(c, 2, 1.0f)
	SYNTH_FLOAT_PARAM(d, 3, 1.0f)
protected:
	static void _bind_methods();
};

class SynthMidiTranspose : public SynthModule {
	GDCLASS(SynthMidiTranspose, SynthModule)
	SYNTH_INT_PARAM(semitones, 0, 0)
protected:
	static void _bind_methods();
};

class SynthDelay : public SynthModule {
	GDCLASS(SynthDelay, SynthModule)
	SYNTH_FLOAT_PARAM(time, 0, 0.33f) // seconds
	SYNTH_FLOAT_PARAM(feedback, 1, 0.4f)
	SYNTH_FLOAT_PARAM(mix, 2, 0.35f)
protected:
	static void _bind_methods();
};

class SynthReverb : public SynthModule {
	GDCLASS(SynthReverb, SynthModule)
	SYNTH_FLOAT_PARAM(room, 0, 0.6f)
	SYNTH_FLOAT_PARAM(damp, 1, 0.5f)
	SYNTH_FLOAT_PARAM(mix, 2, 0.3f)
protected:
	static void _bind_methods();
};

class SynthArpeggiator : public SynthModule {
	GDCLASS(SynthArpeggiator, SynthModule)
	SYNTH_INT_PARAM(division, 0, 4) // steps per beat (4 = 16th notes)
	SYNTH_INT_PARAM(mode, 1, 0) // 0 up, 1 down, 2 up-down, 3 random
	SYNTH_INT_PARAM(octaves, 2, 1) // 1..4
	SYNTH_FLOAT_PARAM(gate, 3, 0.5f)
protected:
	static void _bind_methods();
};

class SynthBitcrusher : public SynthModule {
	GDCLASS(SynthBitcrusher, SynthModule)
	SYNTH_FLOAT_PARAM(bits, 0, 8.0f) // 1..16 bit depth
	SYNTH_FLOAT_PARAM(downsample, 1, 4.0f) // sample-rate reduction factor
	SYNTH_FLOAT_PARAM(mix, 2, 1.0f)
protected:
	static void _bind_methods();
};

class SynthDrive : public SynthModule {
	GDCLASS(SynthDrive, SynthModule)
	SYNTH_FLOAT_PARAM(drive, 0, 3.0f) // overdrive amount
	SYNTH_FLOAT_PARAM(mix, 1, 1.0f)
protected:
	static void _bind_methods();
};

class SynthRingMod : public SynthModule {
	GDCLASS(SynthRingMod, SynthModule)
	SYNTH_FLOAT_PARAM(mix, 0, 1.0f) // dry (input a) .. wet (a * b)
protected:
	static void _bind_methods();
};

class SynthSampleHold : public SynthModule {
	GDCLASS(SynthSampleHold, SynthModule)
	SYNTH_FLOAT_PARAM(rate, 0, 8.0f) // Hz: how often a new random value is latched
protected:
	static void _bind_methods();
};

class SynthPluck : public SynthModule {
	GDCLASS(SynthPluck, SynthModule)
	SYNTH_FLOAT_PARAM(damping, 0, 0.5f) // 0 long/bright .. 1 short/dull
protected:
	static void _bind_methods();
};

class SynthInput : public SynthModule {
	GDCLASS(SynthInput, SynthModule)
	SYNTH_FLOAT_PARAM(value, 0, 0.0f) // set from gameplay; appears as smoothed CV
	SYNTH_FLOAT_PARAM(smooth, 1, 0.5f) // 0 instant .. ~1 slow glide
protected:
	static void _bind_methods();
};

class SynthDrum : public SynthModule {
	GDCLASS(SynthDrum, SynthModule)
	SYNTH_INT_PARAM(type, 0, 0) // 0 kick, 1 snare, 2 hat, 3 tom
	SYNTH_FLOAT_PARAM(tune, 1, 0.0f) // semitones
	SYNTH_FLOAT_PARAM(decay, 2, 1.0f) // length scale
protected:
	static void _bind_methods();
};

class SynthChorus : public SynthModule {
	GDCLASS(SynthChorus, SynthModule)
	SYNTH_FLOAT_PARAM(rate, 0, 1.5f) // LFO rate (Hz)
	SYNTH_FLOAT_PARAM(depth, 1, 0.6f) // 0..1 sweep depth
	SYNTH_FLOAT_PARAM(mix, 2, 0.4f)
protected:
	static void _bind_methods();
};

class SynthPan : public SynthModule {
	GDCLASS(SynthPan, SynthModule)
	SYNTH_FLOAT_PARAM(pan, 0, 0.0f) // -1 left .. 0 center .. +1 right
protected:
	static void _bind_methods();
};

} // namespace godot

#endif // SYNTH_MODULES_HANDLES_H
