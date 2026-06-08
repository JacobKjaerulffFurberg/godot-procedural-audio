#ifndef SYNTH_COMMAND_QUEUE_H
#define SYNTH_COMMAND_QUEUE_H

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace synth {

// A command sent from the control thread (GDScript/main) to the audio thread.
// POD only. Field meanings depend on `type`:
//   ADD_MODULE     a=id, b=type
//   REMOVE_MODULE  a=id
//   CONNECT        a=src_id, b=src_port, c=dst_id, d=dst_port
//   DISCONNECT     a=src_id, b=src_port, c=dst_id, d=dst_port
//   SET_PARAM      a=module_id, b=param_index, value=new value
//   NOTE_ON        a=midi, value=velocity
//   NOTE_OFF       a=midi
//   SET_GLOBAL     a=global_id, value=new value
//   CLEAR_PATCH    (none)
//   SEQ_PLAY       value=1 start / 0 stop (all sequencers in this engine)
//   SEQ_BPM        a=seq_module_id, value=bpm
//   SEQ_GATE       a=seq_module_id, value=gate fraction [0..1]
//   SEQ_SWING      a=seq_module_id, value=swing [0..~0.75]
//   SEQ_STEP       a=seq_module_id, b=index, c=on(0/1), value=midi note
//   SEQ_ENABLE     value=1 master enable / 0 mute (the "armed" gate)
struct Command {
	enum Type : uint32_t {
		NONE = 0,
		ADD_MODULE,
		REMOVE_MODULE,
		CONNECT,
		DISCONNECT,
		SET_PARAM,
		NOTE_ON,
		NOTE_OFF,
		SET_GLOBAL,
		CLEAR_PATCH,
		SEQ_PLAY,
		SEQ_BPM,
		SEQ_GATE,
		SEQ_SWING,
		SEQ_STEP,
		SEQ_ENABLE,
		SET_VOICES, // a = voice count (1..32)
		SEQ_COUNT,  // a = seq_module_id, b = step count (loop length)
	};

	Type type = NONE;
	uint32_t a = 0;
	uint32_t b = 0;
	uint32_t c = 0;
	uint32_t d = 0;
	float value = 0.0f;
};

// An event sent from the audio thread back to the main thread (drained each
// frame; emitted as a Godot signal there).
struct Event {
	enum Type : uint32_t {
		NONE = 0,
		SEQ_STEP, // a sequencer fired a note: seq_id, step, note, value=velocity
	};
	Type type = NONE;
	uint32_t seq_id = 0;
	uint32_t step = 0;
	int32_t note = 0;
	float value = 0.0f;
};

// Single-producer / single-consumer lock-free ring buffer.
template <typename T, size_t Capacity>
class RingBuffer {
	static_assert((Capacity & (Capacity - 1)) == 0, "Capacity must be a power of two");

public:
	bool push(const T &v) {
		const size_t head = write_.load(std::memory_order_relaxed);
		const size_t next = (head + 1) & (Capacity - 1);
		if (next == read_.load(std::memory_order_acquire)) {
			return false;
		}
		buffer_[head] = v;
		write_.store(next, std::memory_order_release);
		return true;
	}

	bool pop(T &out) {
		const size_t tail = read_.load(std::memory_order_relaxed);
		if (tail == write_.load(std::memory_order_acquire)) {
			return false;
		}
		out = buffer_[tail];
		read_.store((tail + 1) & (Capacity - 1), std::memory_order_release);
		return true;
	}

private:
	T buffer_[Capacity];
	std::atomic<size_t> write_{ 0 };
	std::atomic<size_t> read_{ 0 };
};

template <size_t Capacity>
using CommandQueue = RingBuffer<Command, Capacity>;

} // namespace synth

#endif // SYNTH_COMMAND_QUEUE_H
