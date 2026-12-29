#pragma once
#include "Settings.h"

namespace stsynth
{

/** Drive, chorus, phaser, delay, reverb, EQ, compressor and width, in the order of the patch. Stereo, real-time safe.
    Nothing is reported to the host as latency: only the drive delays, dry and driven alike, by the same 1.3 ms at 48 kHz (0.5 ms at 96)
    whatever its settings, and only while it is on. */
class Effects
{
public:
    Effects();
    ~Effects();
    void prepare (double sampleRate, int maxBlock);
    void reset() noexcept;
    /** In place, any n up to maxBlock. `values`: the targets from target::firstFx on, modulated; gliding between calls is done here, also
        when an effect goes on or off, moves in the chain or changes its type. */
    void process (float* left, float* right, int n, const Settings&, const Values& values, const Transport&) noexcept;
    /** How long it can ring on after the input has gone, for the host. */
    double getTailSeconds (const Settings&) const noexcept;
    /** True once nothing rings any more and the meters are down: process() can then be left out until there is sound again. What has
        changed meanwhile holds at once. */
    bool isSilent() const noexcept;
    /** Instead of process() while isSilent(): the next sound begins a cell of its own. */
    void rest() noexcept;
    /** Pictures, any thread: peak level (0..1) behind each effect (by Fx), and the compressor's gain change in dB. */
    std::array<std::atomic<float>, kNumFx> level {};
    std::atomic<float> compGainDb { 0.0f };          // what it takes away (0 or below), without the makeup
    /** The EQ's curve in dB at hz. */
    static float eqResponseDb (const Values&, float hz, double sampleRate) noexcept;
    /** The drive's curve (amount 0..1) for x -1..1. */
    static float driveCurve (DriveType, float amount, float x) noexcept;
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

} // namespace stsynth
