#ifndef SYNTH_ADSR_H
#define SYNTH_ADSR_H

#include <cmath>

namespace synth {

// DAHDSR envelope: Delay -> Attack -> Hold -> Decay -> Sustain -> Release.
// Delay and Hold default to 0, in which case it behaves like a plain ADSR.
// Audio-thread only. process() returns the current level in [0, 1].
class ADSR {
public:
	void set_sample_rate(double sr) {
		sample_rate_ = sr > 0.0 ? sr : 48000.0;
		recalc();
	}

	void set_delay(float seconds) { delay_ = seconds; recalc(); }
	void set_attack(float seconds) { attack_ = seconds; recalc(); }
	void set_hold(float seconds) { hold_ = seconds; recalc(); }
	void set_decay(float seconds) { decay_ = seconds; recalc(); }
	void set_sustain(float level) { sustain_ = level; }
	void set_release(float seconds) { release_ = seconds; recalc(); }

	void gate(bool on) {
		if (on) {
			if (delay_samples_ > 0) {
				stage_ = DELAY;
				delay_count_ = 0;
			} else {
				stage_ = ATTACK;
			}
		} else if (stage_ != IDLE) {
			stage_ = RELEASE;
		}
	}

	bool idle() const { return stage_ == IDLE; }

	inline float process() {
		switch (stage_) {
			case DELAY:
				level_ = 0.0f;
				if (++delay_count_ >= delay_samples_) {
					stage_ = ATTACK;
				}
				break;
			case ATTACK:
				level_ += a_inc_;
				if (level_ >= 1.0f) {
					level_ = 1.0f;
					if (hold_samples_ > 0) {
						stage_ = HOLD;
						hold_count_ = 0;
					} else {
						stage_ = DECAY;
					}
				}
				break;
			case HOLD:
				level_ = 1.0f;
				if (++hold_count_ >= hold_samples_) {
					stage_ = DECAY;
				}
				break;
			case DECAY:
				level_ += (sustain_ - level_) * d_coef_;
				if (std::fabs(level_ - sustain_) < 1e-4f) {
					level_ = sustain_;
					stage_ = SUSTAIN;
				}
				break;
			case SUSTAIN:
				level_ = sustain_;
				break;
			case RELEASE:
				level_ += (0.0f - level_) * r_coef_;
				if (level_ < 1e-4f) {
					level_ = 0.0f;
					stage_ = IDLE;
				}
				break;
			case IDLE:
			default:
				level_ = 0.0f;
				break;
		}
		return level_;
	}

private:
	enum Stage { IDLE, DELAY, ATTACK, HOLD, DECAY, SUSTAIN, RELEASE };

	void recalc() {
		delay_samples_ = static_cast<int>(delay_ * sample_rate_);
		hold_samples_ = static_cast<int>(hold_ * sample_rate_);
		a_inc_ = attack_ > 0.0f ? static_cast<float>(1.0 / (attack_ * sample_rate_)) : 1.0f;
		d_coef_ = decay_ > 0.0f ? static_cast<float>(1.0 - std::exp(-3.0 / (decay_ * sample_rate_))) : 1.0f;
		r_coef_ = release_ > 0.0f ? static_cast<float>(1.0 - std::exp(-3.0 / (release_ * sample_rate_))) : 1.0f;
	}

	double sample_rate_ = 48000.0;
	float delay_ = 0.0f;
	float attack_ = 0.005f;
	float hold_ = 0.0f;
	float decay_ = 0.12f;
	float sustain_ = 0.7f;
	float release_ = 0.25f;

	int delay_samples_ = 0;
	int hold_samples_ = 0;
	int delay_count_ = 0;
	int hold_count_ = 0;

	float a_inc_ = 0.001f;
	float d_coef_ = 0.01f;
	float r_coef_ = 0.01f;

	float level_ = 0.0f;
	Stage stage_ = IDLE;
};

} // namespace synth

#endif // SYNTH_ADSR_H
