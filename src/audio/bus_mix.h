#pragma once

// A bus's own part of the mix (design 0044, D4): its gain and its low-pass filter, run on
// SDL's audio thread in the bus's group callback, and a peak meter. The loop's thread sets
// the targets and reads the peak, through atomics, so neither waits for the other (D8).

#include <array>
#include <atomic>

namespace mote::audio {

/// A second-order Butterworth low-pass (Q = 1/√2), from Robert Bristow-Johnson's "Audio EQ
/// Cookbook", in transposed direct form II, for one channel.
class LowPass
{
public:
    /// Sets the cutoff, in hertz, for a sample rate of `rate`.
    void tune(float cutoff, float rate) noexcept;
    float operator()(float in) noexcept
    {
        const float out = m_b0 * in + m_z1;
        m_z1 = m_b1 * in - m_a1 * out + m_z2;
        m_z2 = m_b2 * in - m_a2 * out;
        return out;
    }
    void reset() noexcept { m_z1 = m_z2 = 0; }

private:
    float m_b0 = 1, m_b1 = 0, m_b2 = 0, m_a1 = 0, m_a2 = 0;
    float m_z1 = 0, m_z2 = 0;
};

/// The highest cutoff that filters: at or above it, the low-pass is left out.
constexpr float low_pass_off = 20000;

class BusMix
{
public:
    /// The most channels a bus filters; more are passed through with only the gain.
    static constexpr int max_channels = 8;

    /// From the loop's thread: what the next buffers move to.
    void set(float gain, float low_pass) noexcept
    {
        m_gain_target.store(gain, std::memory_order_relaxed);
        m_low_pass_target.store(low_pass, std::memory_order_relaxed);
    }
    /// From the loop's thread: the loudest sample since the last call, and starts again.
    float take_peak() noexcept { return m_peak.exchange(0, std::memory_order_relaxed); }

    /// On the audio thread: `samples` interleaved floats of `channels` channels at `rate`
    /// hertz, changed in place. The gain moves to its target across the buffer, so a change
    /// doesn't click.
    void process(float *pcm, int samples, int channels, int rate) noexcept;

private:
    std::atomic<float> m_gain_target{ 1 };
    std::atomic<float> m_low_pass_target{ low_pass_off };
    std::atomic<float> m_peak{ 0 };
    // The audio thread's own.
    float m_gain = 1;
    float m_low_pass = low_pass_off;
    bool m_filtering = false;
    std::array<LowPass, max_channels> m_filters{ };
};

} // namespace mote::audio
