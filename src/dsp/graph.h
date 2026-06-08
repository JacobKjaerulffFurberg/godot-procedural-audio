#ifndef SYNTH_GRAPH_H
#define SYNTH_GRAPH_H

#include <cstdint>
#include <unordered_map>
#include <vector>

#include "graph_module.h"
#include "modules.h"

namespace synth {

// --- Patch: the shared, authoritative description of the graph ----------------
struct ModuleSpec {
	uint32_t id = 0;
	int type = 0;
	float params[MAX_PARAMS] = { 0 };
};

struct Connection {
	uint32_t src_id = 0;
	int src_port = 0;
	uint32_t dst_id = 0;
	int dst_port = 0;
};

struct Patch {
	std::vector<ModuleSpec> modules;
	std::vector<Connection> connections;

	ModuleSpec *find(uint32_t id) {
		for (auto &m : modules) {
			if (m.id == id) {
				return &m;
			}
		}
		return nullptr;
	}

	void add_module(uint32_t id, int type);
	void remove_module(uint32_t id);
	void connect(uint32_t s, int sp, uint32_t d, int dp);
	void disconnect(uint32_t s, int sp, uint32_t d, int dp);
};

// Sensible default params per module type when a node is added.
inline void default_params(int type, float *p) {
	for (int i = 0; i < MAX_PARAMS; ++i) {
		p[i] = 0.0f;
	}
	switch (type) {
		case MOD_OSC: p[0] = 1.0f; /*saw*/ p[1] = 0.0f; p[2] = 0.0f; p[3] = 0.5f; p[4] = 0.0f; break;
		case MOD_NOISE: p[0] = 0.0f; /*white*/ break;
		case MOD_FILTER: p[0] = 2200.0f; p[1] = 0.3f; p[2] = 0.0f; p[3] = 0.0f; /*LP*/ break;
		case MOD_ADSR: p[0] = 0.0f; p[1] = 0.005f; p[2] = 0.0f; p[3] = 0.15f; p[4] = 0.75f; p[5] = 0.3f; break;
		case MOD_LFO: p[0] = 5.0f; p[1] = 0.0f; break;
		case MOD_VCA: p[0] = 1.0f; break;
		case MOD_MIXER: p[0] = 1.0f; p[1] = 1.0f; p[2] = 1.0f; p[3] = 1.0f; break;
		case MOD_MIDI_ARP: p[0] = 4.0f; p[1] = 0.0f; p[2] = 1.0f; p[3] = 0.5f; break;
		case MOD_DELAY: p[0] = 0.33f; p[1] = 0.4f; p[2] = 0.35f; break;
		case MOD_REVERB: p[0] = 0.6f; p[1] = 0.5f; p[2] = 0.3f; break;
		case MOD_BITCRUSHER: p[0] = 8.0f; p[1] = 4.0f; p[2] = 1.0f; break;
		case MOD_DRIVE: p[0] = 3.0f; p[1] = 1.0f; break;
		case MOD_RINGMOD: p[0] = 1.0f; break;
		case MOD_SAMPLEHOLD: p[0] = 8.0f; break;
		case MOD_PLUCK: p[0] = 0.5f; break;
		case MOD_INPUT: p[0] = 0.0f; p[1] = 0.5f; break;
		case MOD_DRUM: p[0] = 0.0f; p[1] = 0.0f; p[2] = 1.0f; break;
		case MOD_CHORUS: p[0] = 1.5f; p[1] = 0.6f; p[2] = 0.4f; break;
		case MOD_PAN: p[0] = 0.0f; break;
		default: break;
	}
}

inline void Patch::add_module(uint32_t id, int type) {
	if (find(id)) {
		return;
	}
	ModuleSpec s;
	s.id = id;
	s.type = type;
	default_params(type, s.params);
	modules.push_back(s);
}

inline void Patch::remove_module(uint32_t id) {
	for (size_t i = 0; i < connections.size();) {
		if (connections[i].src_id == id || connections[i].dst_id == id) {
			connections.erase(connections.begin() + i);
		} else {
			++i;
		}
	}
	for (size_t i = 0; i < modules.size(); ++i) {
		if (modules[i].id == id) {
			modules.erase(modules.begin() + i);
			break;
		}
	}
}

inline void Patch::connect(uint32_t s, int sp, uint32_t d, int dp) {
	for (auto &c : connections) {
		if (c.src_id == s && c.src_port == sp && c.dst_id == d && c.dst_port == dp) {
			return; // already present
		}
	}
	connections.push_back({ s, sp, d, dp });
}

inline void Patch::disconnect(uint32_t s, int sp, uint32_t d, int dp) {
	for (size_t i = 0; i < connections.size(); ++i) {
		const Connection &c = connections[i];
		if (c.src_id == s && c.src_port == sp && c.dst_id == d && c.dst_port == dp) {
			connections.erase(connections.begin() + i);
			return;
		}
	}
}

// --- VoiceGraph: one concrete, processable instance of a Patch ----------------
class VoiceGraph {
public:
	~VoiceGraph() { clear(); }

	// Recreate all module instances from the patch specs. Resets DSP state.
	void build(const Patch &patch, double sr, int max_block) {
		clear();
		sr_ = sr;
		max_block_ = max_block;
		index_of_.clear();
		for (size_t i = 0; i < patch.modules.size(); ++i) {
			const ModuleSpec &spec = patch.modules[i];
			GraphModule *m = make_module(spec.type, max_block);
			if (!m) {
				continue;
			}
			m->set_params(spec.params);
			m->prepare(sr);
			index_of_[spec.id] = static_cast<int>(modules_.size());
			modules_.push_back(m);
			types_.push_back(spec.type);
		}
		relink(patch);
	}

	// Recompute routing/order only (modules and their state are preserved).
	void relink(const Patch &patch) {
		const int count = static_cast<int>(modules_.size());
		inputs_.assign(count, std::vector<std::vector<SrcRef>>());
		for (int mi = 0; mi < count; ++mi) {
			inputs_[mi].assign(modules_[mi]->nin(), std::vector<SrcRef>());
		}

		std::vector<std::vector<int>> adj(count);
		std::vector<int> indeg(count, 0);

		for (const Connection &c : patch.connections) {
			auto si = index_of_.find(c.src_id);
			auto di = index_of_.find(c.dst_id);
			if (si == index_of_.end() || di == index_of_.end()) {
				continue;
			}
			const int s = si->second;
			const int d = di->second;
			if (c.src_port < 0 || c.src_port >= modules_[s]->nout()) {
				continue;
			}
			if (c.dst_port < 0 || c.dst_port >= modules_[d]->nin()) {
				continue;
			}
			inputs_[d][c.dst_port].push_back({ s, c.src_port });
			adj[s].push_back(d);
			indeg[d]++;
		}

		// Kahn topological sort; leftover (cyclic) nodes appended in index order.
		order_.clear();
		std::vector<int> stack;
		std::vector<int> deg = indeg;
		for (int i = 0; i < count; ++i) {
			if (deg[i] == 0) {
				stack.push_back(i);
			}
		}
		std::vector<bool> done(count, false);
		while (!stack.empty()) {
			const int u = stack.back();
			stack.pop_back();
			if (done[u]) {
				continue;
			}
			done[u] = true;
			order_.push_back(u);
			for (int v : adj[u]) {
				if (--deg[v] == 0) {
					stack.push_back(v);
				}
			}
		}
		for (int i = 0; i < count; ++i) {
			if (!done[i]) {
				order_.push_back(i); // part of a cycle: 1-block-delayed feedback
			}
		}

		out_index_ = -1;
		for (int i = 0; i < count; ++i) {
			if (types_[i] == MOD_OUTPUT || types_[i] == MOD_MASTER_OUT) {
				out_index_ = i;
				break;
			}
		}
	}

	void reset_voice() {
		for (GraphModule *m : modules_) {
			m->reset();
		}
	}

	// Process the whole voice into its Output module's input buffer.
	void process(int n, const VoiceContext &ctx) {
		for (int mi : order_) {
			GraphModule *m = modules_[mi];
			const int nin = m->nin();
			for (int port = 0; port < nin; ++port) {
				float *dst = m->in_[port].data();
				const std::vector<SrcRef> &srcs = inputs_[mi][port];
				if (srcs.empty()) {
					const float def = m->input_default(port);
					for (int i = 0; i < n; ++i) {
						dst[i] = def;
					}
				} else {
					for (int i = 0; i < n; ++i) {
						dst[i] = 0.0f;
					}
					for (const SrcRef &s : srcs) {
						const float *src = modules_[s.module]->out_[s.port].data();
						for (int i = 0; i < n; ++i) {
							dst[i] += src[i];
						}
					}
				}
			}
			m->process(n, ctx);
		}
	}

	// The output module's first input (left channel for the master graph, or the
	// mono voice result), or nullptr if there's no Output/MasterOut module.
	const float *output() const {
		if (out_index_ < 0) {
			return nullptr;
		}
		return modules_[out_index_]->in_[0].data();
	}

	// The output module's right channel (in_[1]), or nullptr if its right input
	// isn't actually wired (a mono patch) -- the caller mirrors left to right.
	const float *output_r() const {
		if (out_index_ < 0 || modules_[out_index_]->nin() < 2) {
			return nullptr;
		}
		if (out_index_ >= static_cast<int>(inputs_.size()) ||
				inputs_[out_index_].size() < 2 || inputs_[out_index_][1].empty()) {
			return nullptr;
		}
		return modules_[out_index_]->in_[1].data();
	}

private:
	struct SrcRef {
		int module;
		int port;
	};

	void clear() {
		for (GraphModule *m : modules_) {
			delete m;
		}
		modules_.clear();
		types_.clear();
		order_.clear();
		inputs_.clear();
		out_index_ = -1;
	}

	std::vector<GraphModule *> modules_;
	std::vector<int> types_;
	std::vector<int> order_;
	std::vector<std::vector<std::vector<SrcRef>>> inputs_; // [module][port] -> sources
	std::unordered_map<uint32_t, int> index_of_;
	int out_index_ = -1;
	double sr_ = 48000.0;
	int max_block_ = 1024;
};

} // namespace synth

#endif // SYNTH_GRAPH_H
