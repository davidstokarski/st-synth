#include "Content.h"

namespace stsynth
{

int Wavetable::levelFor (double increment) noexcept
{
    // level L ends at harmonic 1024 >> L, which must stay below half the sample rate
    int level = 0;
    for (double top = 1024.0 * std::abs (increment); top > 0.5 && level < kLevels - 1; top *= 0.5) ++level;
    return level;
}

std::shared_ptr<const Wavetable> Wavetable::build (const juce::String& name, const std::vector<std::vector<float>>& cycles)
{
    constexpr int half = kSize / 2;
    auto t = std::make_shared<Wavetable>();
    t->name = name;
    t->numFrames = juce::jlimit (1, kMaxFrames, (int) cycles.size());
    t->data.assign ((size_t) t->numFrames * (size_t) kLevels * (size_t) (kSize + kGuard), 0.0f);
    t->rms.assign ((size_t) t->numFrames, 1.0f);
    st::dsp::RealFft fft (11);
    std::vector<float> time ((size_t) kSize), re ((size_t) half), im ((size_t) half), re2, im2;
    for (int f = 0; f < t->numFrames; ++f)
    {
        std::fill (time.begin(), time.end(), 0.0f);
        const size_t length = f < (int) cycles.size() ? cycles[(size_t) f].size() : 0;
        if (length >= 2)
        {
            // cubic through the cycle, which closes on itself; the levels below take out what lies above its own top
            const auto& c = cycles[(size_t) f];
            for (int i = 0; i < kSize; ++i)
            {
                const double at = (double) i * (double) length / kSize;
                const size_t k = (size_t) at;
                const float u = (float) (at - (double) k);
                auto s = [&] (size_t d) { const float v = c[(k + length - 1 + d) % length]; return std::isfinite (v) ? v : 0.0f; };
                const float a = s (0), b = s (1), d = s (2), e = s (3);
                time[(size_t) i] = b + 0.5f * u * (d - a + u * (2.0f * a - 5.0f * b + 4.0f * d - e + u * (3.0f * (b - d) + e - a)));
            }
        }
        fft.forward (time.data(), re.data(), im.data());
        re[0] = im[0] = 0.0f;                                   // neither DC nor the harmonic at half the size
        const int own = (int) juce::jmin ((size_t) half - 1, juce::jmax ((size_t) 1, length / 2));
        for (int k = own + 1; k < half; ++k) re[(size_t) k] = im[(size_t) k] = 0.0f;

        float gain = 0.0f;
        for (int level = 0; level < kLevels; ++level)
        {
            re2 = re;
            im2 = im;
            for (int k = (1024 >> level) + 1; k < half; ++k) re2[(size_t) k] = im2[(size_t) k] = 0.0f;
            fft.inverse (re2.data(), im2.data(), time.data());
            if (level == 0)
            {
                float peak = 0.0f;
                double sum = 0.0;
                for (float v : time) { peak = juce::jmax (peak, std::abs (v)); sum += (double) v * v; }
                gain = peak > 1.0e-6f ? 1.0f / peak : 0.0f;
                t->rms[(size_t) f] = juce::jmax (0.05f, gain * (float) std::sqrt (sum / kSize));
            }
            float* d = t->data.data() + ((size_t) f * (size_t) kLevels + (size_t) level) * (size_t) (kSize + kGuard);
            for (int i = 0; i < kSize + kGuard; ++i) d[i] = gain * time[(size_t) (i % kSize)];
        }
    }
    return t;
}

} // namespace stsynth
