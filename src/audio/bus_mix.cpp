// A bus's gain, low-pass and meter (design 0044, D4), on SDL's audio thread.

#include "audio/bus_mix.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace mote::audio {

void LowPass::tune(float cutoff, float rate) noexcept
{
    // Below the Nyquist frequency, with a margin: the cookbook's formulas fold over above it.
    const float f = std::clamp(cutoff, 10.0f, rate * 0.45f);
    const float w = 2.0f * std::numbers::pi_v<float> * f / rate;
    const float cos_w = std::cos(w);
    // sin(w) / 2Q, with Q = 1/√2.
    const float alpha = std::sin(w) / std::numbers::sqrt2_v<float>;
    const float a0 = 1.0f + alpha;
    m_b0 = (1.0f - cos_w) / 2.0f / a0;
    m_b1 = (1.0f - cos_w) / a0;
    m_b2 = m_b0;
    m_a1 = -2.0f * cos_w / a0;
    m_a2 = (1.0f - alpha) / a0;
}

void BusMix::process(float *pcm, int samples, int channels, int rate) noexcept
{
    if (channels <= 0 || samples <= 0 || rate <= 0)
        return;
    const float gain_to = m_gain_target.load(std::memory_order_relaxed);
    const float low_pass = m_low_pass_target.load(std::memory_order_relaxed);
    const bool filtering = low_pass < low_pass_off;
    if (filtering && !m_filtering) {
        for (LowPass &f : m_filters)
            f.reset();
    }
    m_filtering = filtering;
    if (filtering && low_pass != m_low_pass) {
        for (LowPass &f : m_filters)
            f.tune(low_pass, static_cast<float>(rate));
    }
    m_low_pass = low_pass;

    const int frames = samples / channels;
    const float gain_from = m_gain;
    const float step = frames > 0 ? (gain_to - gain_from) / static_cast<float>(frames) : 0.0f;
    float peak = 0;
    for (int i = 0; i < frames; ++i) {
        const float gain = gain_from + step * static_cast<float>(i + 1);
        float *frame = pcm + static_cast<std::ptrdiff_t>(i) * channels;
        for (int c = 0; c < channels; ++c) {
            float v = frame[c];
            if (filtering && c < max_channels)
                v = m_filters[static_cast<std::size_t>(c)](v);
            v *= gain;
            // A filter's tail decays into denormals, which are slow on some CPUs: flush them.
            if (std::fabs(v) < 1e-20f)
                v = 0;
            frame[c] = v;
            peak = std::max(peak, std::fabs(v));
        }
    }
    m_gain = gain_to;
    // The loop's thread may take the peak meanwhile: keep the larger of the two.
    float was = m_peak.load(std::memory_order_relaxed);
    while (peak > was && !m_peak.compare_exchange_weak(was, peak, std::memory_order_relaxed)) { }
}

} // namespace mote::audio
