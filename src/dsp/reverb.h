#ifndef SYNTH_REVERB_H
#define SYNTH_REVERB_H

#include <vector>

#include "denorm.h"

namespace synth {

// Freeverb (Schroeder/Moorer): 8 parallel comb filters + 4 series allpasses per
// channel. Mono in -> stereo out. Buffers allocated in prepare(); processing is
// alloc-free. Classic, good-sounding, cheap.

class fvComb {
public:
	void set_buffer(int size) {
		buf_.assign(size > 0 ? size : 1, 0.0f);
		idx_ = 0;
		store_ = 0.0f;
	}
	void set_damp(float d) {
		damp1_ = d;
		damp2_ = 1.0f - d;
	}
	void set_feedback(float f) { feedback_ = f; }

	inline float process(float input) {
		float output = buf_[idx_];
		store_ = flush_denorm(output * damp2_ + store_ * damp1_);
		buf_[idx_] = input + store_ * feedback_;
		if (++idx_ >= static_cast<int>(buf_.size())) {
			idx_ = 0;
		}
		return output;
	}

private:
	std::vector<float> buf_;
	int idx_ = 0;
	float store_ = 0.0f;
	float damp1_ = 0.0f;
	float damp2_ = 1.0f;
	float feedback_ = 0.0f;
};

class fvAllpass {
public:
	void set_buffer(int size) {
		buf_.assign(size > 0 ? size : 1, 0.0f);
		idx_ = 0;
	}

	inline float process(float input) {
		const float bufout = buf_[idx_];
		const float output = -input + bufout;
		buf_[idx_] = input + bufout * kFeedback;
		if (++idx_ >= static_cast<int>(buf_.size())) {
			idx_ = 0;
		}
		return output;
	}

private:
	static constexpr float kFeedback = 0.5f;
	std::vector<float> buf_;
	int idx_ = 0;
};

class Freeverb {
public:
	void prepare(double sr) {
		const double scale = sr / 44100.0;
		static const int comb_tuning[8] = { 1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617 };
		static const int allpass_tuning[4] = { 556, 441, 341, 225 };
		const int spread = static_cast<int>(23 * scale);

		for (int i = 0; i < 8; ++i) {
			combL_[i].set_buffer(static_cast<int>(comb_tuning[i] * scale));
			combR_[i].set_buffer(static_cast<int>(comb_tuning[i] * scale) + spread);
		}
		for (int i = 0; i < 4; ++i) {
			allL_[i].set_buffer(static_cast<int>(allpass_tuning[i] * scale));
			allR_[i].set_buffer(static_cast<int>(allpass_tuning[i] * scale) + spread);
		}
		update();
	}

	void set_room(float r) { room_ = r; update(); }
	void set_damp(float d) { damp_ = d; update(); }
	void set_width(float w) { width_ = w; }
	void set_mix(float m) { mix_ = m; }

	void process_block(float *L, float *R, int n) {
		for (int i = 0; i < n; ++i) {
			const float in = (L[i] + R[i]) * kGain;
			float oL = 0.0f;
			float oR = 0.0f;
			for (int c = 0; c < 8; ++c) {
				oL += combL_[c].process(in);
				oR += combR_[c].process(in);
			}
			for (int a = 0; a < 4; ++a) {
				oL = allL_[a].process(oL);
				oR = allR_[a].process(oR);
			}
			const float wet1 = width_ * 0.5f + 0.5f;
			const float wet2 = (1.0f - width_) * 0.5f;
			const float wetL = oL * wet1 + oR * wet2;
			const float wetR = oR * wet1 + oL * wet2;
			L[i] = L[i] * (1.0f - mix_) + wetL * mix_;
			R[i] = R[i] * (1.0f - mix_) + wetR * mix_;
		}
	}

private:
	void update() {
		const float fb = room_ * 0.28f + 0.7f;
		const float d1 = damp_ * 0.4f;
		for (int i = 0; i < 8; ++i) {
			combL_[i].set_feedback(fb);
			combL_[i].set_damp(d1);
			combR_[i].set_feedback(fb);
			combR_[i].set_damp(d1);
		}
	}

	static constexpr float kGain = 0.015f;

	fvComb combL_[8];
	fvComb combR_[8];
	fvAllpass allL_[4];
	fvAllpass allR_[4];

	float room_ = 0.5f;
	float damp_ = 0.5f;
	float width_ = 1.0f;
	float mix_ = 0.0f;
};

} // namespace synth

#endif // SYNTH_REVERB_H
