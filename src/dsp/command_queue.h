#ifndef SYNTH_COMMAND_QUEUE_H
#define SYNTH_COMMAND_QUEUE_H

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace synth {

// A command sent from the control thread (GDScript/main) to the audio thread.
// POD only — never carries pointers to heap-managed Godot objects.
struct Command {
	enum Type : uint32_t {
		NONE = 0,
		SET_FREQUENCY, // value = Hz (glides toward it)
		SET_GAIN,      // value = linear amplitude
		SET_WAVEFORM,  // value = waveform enum (as float)
		NOTE_ON,       // target = MIDI note, value = velocity [0,1]
		NOTE_OFF,      // target = MIDI note
		SET_PARAM,     // target = ParamId, value = new value
	};

	Type type = NONE;
	uint32_t target = 0; // MIDI note or ParamId depending on type
	float value = 0.0f;
};

// Single-producer / single-consumer lock-free ring buffer.
// Producer = control thread (push). Consumer = audio thread (pop).
// Capacity must be a power of two.
template <size_t Capacity>
class CommandQueue {
	static_assert((Capacity & (Capacity - 1)) == 0, "Capacity must be a power of two");

public:
	// Control thread only.
	bool push(const Command &cmd) {
		const size_t head = write_.load(std::memory_order_relaxed);
		const size_t next = (head + 1) & (Capacity - 1);
		if (next == read_.load(std::memory_order_acquire)) {
			return false; // full — drop (control thread can retry next frame)
		}
		buffer_[head] = cmd;
		write_.store(next, std::memory_order_release);
		return true;
	}

	// Audio thread only.
	bool pop(Command &out) {
		const size_t tail = read_.load(std::memory_order_relaxed);
		if (tail == write_.load(std::memory_order_acquire)) {
			return false; // empty
		}
		out = buffer_[tail];
		read_.store((tail + 1) & (Capacity - 1), std::memory_order_release);
		return true;
	}

private:
	Command buffer_[Capacity];
	std::atomic<size_t> write_{ 0 };
	std::atomic<size_t> read_{ 0 };
};

} // namespace synth

#endif // SYNTH_COMMAND_QUEUE_H
