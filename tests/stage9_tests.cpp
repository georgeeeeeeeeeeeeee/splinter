// The buffer view's groundwork (buffer view plan, Phase 0, George 12 Dec 2026): the overview spans the whole
// recording, and the UI can read every tick in order without locks.
#include "TestUtil.h"
#include "dsp/RecordBuffer.h"
#include "dsp/TickTap.h"

#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <thread>

using namespace fault;
using namespace fault::test;

TEST_CASE ("The overview holds the whole 65 s recording, so the tape strip can draw any point", "[stage9][overview]")
{
    dsp::Engine e;
    dsp::EngineParams p;
    e.setParams (p);
    e.prepare (kSr, 4096);
    const auto in = noise (4096);
    std::vector<float> outL (4096), outR (4096);
    const auto cap = (int64_t) (dsp::RecordBuffer::kSeconds * kSr);
    for (int64_t done = 0; done < cap + (int64_t) (5.0 * kSr); done += 4096)
    {
        e.setTransport ({ true, false, 120.0, 0.0 });
        e.process (in.data(), in.data(), outL.data(), outR.data(), 4096);
    }
    const auto& o = e.overview();
    const int64_t held = (o.count() - o.oldest()) * dsp::Overview::kBucket;
    INFO ("held " << held << " samples of " << cap);
    CHECK (held >= cap - dsp::Overview::kBucket);   // every bucket of the recording, one bucket of slack
    float b[4];
    o.bucket (o.oldest(), b);
    CHECK (b[1] > b[0]);                            // the oldest bucket still has audio in it
}

TEST_CASE ("The UI reads 1,000 ticks from the audio side, all of them, in order, with no locks", "[stage9][ticks]")
{
    dsp::Engine e;
    dsp::EngineParams p;
    p.time = 1.0f;   // the internal clock at its fastest, 80 Hz
    e.setParams (p);
    e.prepare (kSr, 512);
    const auto in = noise (512);
    std::atomic<bool> done { false };

    std::thread audio ([&] {
        std::vector<float> outL (512), outR (512);
        while (e.ticksWritten() < 1000)
        {
            e.setTransport ({ true, false, 120.0, 0.0 });
            e.process (in.data(), in.data(), outL.data(), outR.data(), 64 + (int) (e.ticksWritten() % 448));
        }
        done = true;
    });

    dsp::TickTap tap;
    std::vector<dsp::TickEvent> got;
    uint64_t dropped = 0;
    while (! done.load())
    {
        dropped += tap.drain (e, [&] (const dsp::TickEvent& t) { got.push_back (t); }).dropped;
        std::this_thread::yield();
    }
    audio.join();
    dropped += tap.drain (e, [&] (const dsp::TickEvent& t) { got.push_back (t); }).dropped;

    REQUIRE (got.size() == (size_t) e.ticksWritten());
    CHECK (got.size() >= 1000);
    CHECK (dropped == 0);
    for (size_t k = 0; k < got.size(); ++k)
    {
        INFO ("tick " << k);
        const auto& now = e.tick (k);   // fewer than 1024 written: every slot still holds its tick
        REQUIRE (got[k].sample == now.sample);
        REQUIRE (got[k].index == now.index);
        REQUIRE (got[k].slice == now.slice);
        REQUIRE (got[k].bendMask == now.bendMask);
        REQUIRE (got[k].breakMask == now.breakMask);
        if (k > 0) REQUIRE (got[k].sample > got[k - 1].sample);
    }
}

TEST_CASE ("A reader far behind skips ahead and says how many it missed", "[stage9][ticks]")
{
    dsp::EngineParams p;
    p.time = 1.0f;
    const auto r = render (Signal ((size_t) (40.0 * kSr)), p, [] (size_t) { return 512; }, 120.0, false);
    REQUIRE (r.ticks.size() > 2000);

    dsp::Engine e;   // the same run again, drained only at the end
    e.setParams (p);
    e.prepare (kSr, 4096);
    const Signal in ((size_t) (40.0 * kSr));
    std::vector<float> outL (512), outR (512);
    for (size_t pos = 0; pos + 512 <= in.size(); pos += 512)
    {
        e.setTransport ({ true, false, 120.0, 0.0 });
        e.process (in.data() + pos, in.data() + pos, outL.data(), outR.data(), 512);
    }
    dsp::TickTap tap;
    std::vector<int64_t> samples;
    const auto res = tap.drain (e, [&] (const dsp::TickEvent& t) { samples.push_back (t.sample); });
    CHECK ((uint64_t) res.read == dsp::TickTap::kRing - dsp::TickTap::kMargin);
    CHECK (res.dropped == e.ticksWritten() - (uint64_t) res.read);
    REQUIRE (! samples.empty());
    CHECK (samples.back() == e.tick (e.ticksWritten() - 1).sample);   // it ends on the newest tick
}
