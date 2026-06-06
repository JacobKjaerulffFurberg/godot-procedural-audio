#ifndef SYNTH_ENGINE_STATE_H
#define SYNTH_ENGINE_STATE_H

#include "command_queue.h"
#include "graph_module.h"

namespace synth {

// Shared between the control-side AudioStream (SynthEngine) and the audio-thread
// AudioStreamPlayback (SynthPlayback), held by a shared_ptr on both sides so it
// outlives whichever is destroyed first. The only cross-thread channel is the
// lock-free command queue.
struct EngineState {
	CommandQueue<1024> commands;       // main -> audio
	RingBuffer<Event, 1024> events;    // audio -> main
	ScopeRing scope;                   // audio -> main (oscilloscope samples)
};

} // namespace synth

#endif // SYNTH_ENGINE_STATE_H
