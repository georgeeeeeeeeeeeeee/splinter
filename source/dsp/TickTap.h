#pragma once
// The UI's reader of the engine's tick ring (buffer view plan, Phase 0, 12 Dec 2026). One reader, no locks: it copies
// each new TickEvent in order, so the buffer view can stamp the slice each tick acted on. The engine publishes ticks
// with a release store of its count (Engine::ticksWritten); slot i is rewritten only when tick i + kTickRing is
// written. A reader that falls that far behind skips ahead (counted in `dropped`), and a copy the writer may have
// lapped while it was being taken is thrown away, never shown. The UI drains at 60 Hz; the clock's fastest rate is
// far below 1024 ticks per frame, so in practice nothing drops.

#include "dsp/Engine.h"

#include <cstdint>

namespace fault::dsp
{
class TickTap
{
public:
    static constexpr uint64_t kRing = (uint64_t) Engine::kTickRing, kMargin = 64;

    struct Result { int read = 0; uint64_t dropped = 0; };

    // Calls onTick (const TickEvent&) for each tick written since the last drain, oldest first (at most `max`).
    template <typename Fn>
    Result drain (const Engine& e, Fn&& onTick, int max = Engine::kTickRing)
    {
        Result r;
        const uint64_t written = e.ticksWritten();
        if (written < next_) next_ = 0;   // the engine was reset: its count starts again
        if (written - next_ > kRing - kMargin)
        {
            r.dropped += written - (kRing - kMargin) - next_;
            next_ = written - (kRing - kMargin);
        }
        while (next_ < written && r.read < max)
        {
            const TickEvent copy = e.tick (next_);
            if (e.ticksWritten() >= next_ + kRing) { ++r.dropped; ++next_; continue; }   // lapped while copying
            onTick (copy);
            ++r.read;
            ++next_;
        }
        return r;
    }

    uint64_t next() const noexcept { return next_; }
    void reset() noexcept { next_ = 0; }

private:
    uint64_t next_ = 0;
};
} // namespace fault::dsp
