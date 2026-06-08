#include "register_types.h"

#include "synth_engine.h"
#include "synth_module.h"
#include "synth_modules.h"
#include "synth_playback.h"
#include "synth_sequencer.h"

#include <gdextension_interface.h>
#include <godot_cpp/core/defs.hpp>
#include <godot_cpp/godot.hpp>

using namespace godot;

void initialize_synth_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	GDREGISTER_CLASS(SynthModule);
	GDREGISTER_CLASS(SynthOscillator);
	GDREGISTER_CLASS(SynthFilter);
	GDREGISTER_CLASS(SynthADSR);
	GDREGISTER_CLASS(SynthLFO);
	GDREGISTER_CLASS(SynthVCA);
	GDREGISTER_CLASS(SynthMixer);
	GDREGISTER_CLASS(SynthMidiTranspose);
	GDREGISTER_CLASS(SynthArpeggiator);
	GDREGISTER_CLASS(SynthDelay);
	GDREGISTER_CLASS(SynthReverb);
	GDREGISTER_CLASS(SynthSequencer);
	GDREGISTER_CLASS(SynthNoise);
	GDREGISTER_CLASS(SynthBitcrusher);
	GDREGISTER_CLASS(SynthDrive);
	GDREGISTER_CLASS(SynthRingMod);
	GDREGISTER_CLASS(SynthSampleHold);
	GDREGISTER_CLASS(SynthPluck);
	GDREGISTER_CLASS(SynthInput);
	GDREGISTER_CLASS(SynthDrum);
	GDREGISTER_CLASS(SynthChorus);
	GDREGISTER_CLASS(SynthPan);
	GDREGISTER_CLASS(SynthPlayback);
	GDREGISTER_CLASS(SynthEngine);
}

void uninitialize_synth_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
}

extern "C" {
// Entry point referenced by synth.gdextension's `entry_symbol`.
GDExtensionBool GDE_EXPORT synth_library_init(
		GDExtensionInterfaceGetProcAddress p_get_proc_address,
		const GDExtensionClassLibraryPtr p_library,
		GDExtensionInitialization *r_initialization) {
	godot::GDExtensionBinding::InitObject init_obj(p_get_proc_address, p_library, r_initialization);

	init_obj.register_initializer(initialize_synth_module);
	init_obj.register_terminator(uninitialize_synth_module);
	init_obj.set_minimum_library_initialization_level(MODULE_INITIALIZATION_LEVEL_SCENE);

	return init_obj.init();
}
}
