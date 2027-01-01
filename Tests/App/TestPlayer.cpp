// Playback: one track follows another without a gap; crossfade overlaps
// them; ReplayGain's gain is applied; seeking lands where asked.
#include "AppTestHelpers.h"
#include "Check.h"
#include "Player.h"

using namespace kp;

namespace
{
// Plays through, answering "what's next" from a list, and returns all that was heard.
std::vector<float> playThrough (Player& p, std::vector<Player::Item> items, int maxFrames, int answerAfterMs = 0)
{
    p.prepareForTest (48000, 512);
    p.play (items.front());
    size_t next = 1;
    std::vector<float> heard;
    std::vector<float> l (512), r (512);
    bool ended = false;
    while ((int) heard.size() < maxFrames && ! ended)
    {
        for (auto& e : p.poll())
        {
            if (e.kind == Player::Event::Kind::wantsNext && answerAfterMs > 0) juce::Thread::sleep (answerAfterMs);
            if (e.kind == Player::Event::Kind::wantsNext)
                p.setNext (next < items.size() ? std::optional<Player::Item> (items[next++]) : std::nullopt);
            if (e.kind == Player::Event::Kind::ended) ended = true;
        }
        // The decoding thread has had time to fill, so nothing heard is a gap made by the test.
        const auto deadline = juce::Time::getMillisecondCounter() + 2000;
        while (p.bufferedFrames() < 512 && juce::Time::getMillisecondCounter() < deadline)
        {
            juce::Thread::sleep (1);
            for (auto& e : p.poll())
            {
                if (e.kind == Player::Event::Kind::wantsNext && answerAfterMs > 0) juce::Thread::sleep (answerAfterMs);
                if (e.kind == Player::Event::Kind::wantsNext)
                    p.setNext (next < items.size() ? std::optional<Player::Item> (items[next++]) : std::nullopt);
                if (e.kind == Player::Event::Kind::ended) ended = true;
            }
            if (! p.isPlaying()) break;
        }
        if (p.bufferedFrames() == 0 && ! p.isPlaying()) break;
        p.renderForTest (l.data(), r.data(), 512);
        heard.insert (heard.end(), l.begin(), l.end());
    }
    return heard;
}

juce::File ramp (const juce::String& name, int frames, float from, float to)
{
    return test::write (name, test::fmt ("wav", 24), 48000, frames, [=] (int, int i) { return from + (to - from) * (float) i / (float) frames; });
}
} // namespace

TEST ("player: gapless - the next track's first sample follows this one's last")
{
    auto a = ramp ("gapA.wav", 30000, -0.5f, 0.0f);
    auto b = ramp ("gapB.wav", 20000, 0.0f, 0.5f);
    Player p;
    auto heard = playThrough (p, { { a.getFullPathName().toStdString(), 1, 1.0 }, { b.getFullPathName().toStdString(), 2, 1.0 } }, 60000);
    // Every frame of both, in order, with nothing between.
    CHECK ((int) heard.size() >= 50000);
    if (heard.size() < 50000) return;
    int jumps = 0;
    for (int i = 1; i < 50000; ++i)
        if (std::abs (heard[(size_t) i] - heard[(size_t) i - 1]) > 0.001f) ++jumps;
    CHECK_EQ (jumps, 0);
    CHECK (std::abs (heard[29999] - (-0.5f + 0.5f * 29999 / 30000)) < 1e-4f);
    CHECK (std::abs (heard[30000] - 0.0f) < 1e-4f);
    CHECK (std::abs (heard[49999] - 0.5f * 19999 / 20000) < 1e-4f);
    // After the end, silence.
    for (size_t i = 50000; i < heard.size(); ++i) if (heard[i] != 0.0f) { check::fail (__FILE__, __LINE__, "sound after the end"); break; }
}

TEST ("player: ReplayGain's gain is applied per track")
{
    auto a = test::write ("gainA.wav", test::fmt ("wav", 24), 48000, 10000, [] (int, int) { return 0.4f; });
    Player p;
    auto heard = playThrough (p, { { a.getFullPathName().toStdString(), 1, 0.5 } }, 12000);
    CHECK (heard.size() >= 10000);
    if (heard.size() < 10000) return;
    CHECK (std::abs (heard[5000] - 0.2f) < 1e-4f);
}

TEST ("player: crossfade overlaps the tracks")
{
    auto a = test::write ("xA.wav", test::fmt ("wav", 24), 48000, 48000, [] (int, int) { return 0.3f; });
    auto b = test::write ("xB.wav", test::fmt ("wav", 24), 48000, 48000, [] (int, int) { return 0.3f; });
    Player p;
    p.crossfadeSeconds = 0.5f;
    auto heard = playThrough (p, { { a.getFullPathName().toStdString(), 1, 1.0 }, { b.getFullPathName().toStdString(), 2, 1.0 } }, 120000, 600);
    // 1 s + 1 s - 0.5 s overlapping, even when what's next is said late (the decoder waits for it).
    CHECK (heard.size() >= 72000);
    if (heard.size() < 72000) return;
    int last = 0;
    for (int i = 0; i < (int) heard.size(); ++i) if (heard[(size_t) i] != 0.0f) last = i;
    CHECK (std::abs (last - 72000) < 1200);
    // Equal power across the fade: in the middle, cos + sin of 45 degrees.
    CHECK (std::abs (heard[48000 - 12000] - 0.3f * 1.41421f) < 0.02f);
}

TEST ("player: seeking, and position follows")
{
    auto a = ramp ("seek.wav", 96000, 0.0f, 1.0f);
    Player p;
    p.prepareForTest (48000, 512);
    p.play ({ a.getFullPathName().toStdString(), 7, 1.0 });
    test::waitFor ([&] { return p.bufferedFrames() > 4096; });
    std::vector<float> l (512), r (512);
    p.renderForTest (l.data(), r.data(), 512);
    p.poll();
    CHECK_EQ (p.currentToken(), (std::int64_t) 7);
    p.seek (1.0);
    test::waitFor ([&] { p.renderForTest (l.data(), r.data(), 0); return p.bufferedFrames() > 4096 && std::abs (p.position() - 1.0) < 0.001; });
    CHECK (std::abs (p.position() - 1.0) < 0.001);
    p.renderForTest (l.data(), r.data(), 512);
    CHECK (std::abs (l[0] - 0.5f) < 0.001f);
    CHECK (std::abs (p.length() - 2.0) < 0.001);
    p.stop();
    test::waitFor ([&] { return ! p.isPlaying(); });
    CHECK (! p.isPlaying());
}

// The buffer holds the next song's start, or the end, before they're heard. Emptying it isn't hearing it (0039).
TEST ("player: going back in a song's last moments, neither the next song nor the end is said to have come")
{
    auto a = ramp ("backA.wav", 96000, 0.0f, 1.0f), b = ramp ("backB.wav", 96000, 0.0f, 1.0f);
    for (const bool last : { false, true })
    {
        Player p;
        p.prepareForTest (48000, 512);
        p.deviceForTest();
        p.play ({ a.getFullPathName().toStdString(), 1, 1.0 });
        std::vector<float> l (512), r (512);
        bool asked = false;
        int wrong = 0;
        // The window's side, looking as often as it can.
        auto look = [&]
        {
            for (auto& e : p.poll())
            {
                if (e.kind == Player::Event::Kind::wantsNext && e.token == 1)
                    p.setNext (last ? std::nullopt : std::optional<Player::Item> ({ b.getFullPathName().toStdString(), 2, 1.0 }));
                if (e.kind == Player::Event::Kind::wantsNext && e.token == 2) asked = true;
                if (e.kind == Player::Event::Kind::ended || (e.kind == Player::Event::Kind::started && e.token == 2)) ++wrong;
            }
            if (p.currentToken() == 2) ++wrong;
        };
        const auto end = juce::Time::getMillisecondCounter() + 20000;
        auto until = [&] (std::function<bool()> done) { while (! done() && juce::Time::getMillisecondCounter() < end) look(); return done(); };
        for (int k = 0; k < 40; ++k)
        {
            // Heard to 1.6 s of 2, with the next, or the end, read already.
            CHECK (until ([&] { if (p.position() < 1.6 && p.bufferedFrames() > 0) p.renderForTest (l.data(), r.data(), 512); return p.position() >= 1.6; }));
            const int left = 96000 - (int) (p.position() * 48000);
            CHECK (until ([&] { return last ? p.bufferedFrames() >= left - 1 : asked && p.bufferedFrames() > left; }));
            asked = false;
            p.seek (1.2);
            CHECK (until ([&] { p.renderForTest (l.data(), r.data(), 0); return p.position() < 1.3 && p.bufferedFrames() > 4096; }));
        }
        CHECK_EQ (wrong, 0);
    }
}

TEST ("player: the equaliser at 0 dB and the volume at 0 dB leave the sound alone")
{
    auto a = test::write ("neutral.wav", test::fmt ("wav", 24), 48000, 20000, [] (int c, int i) { return test::sine (c, i, 48000.0); });
    Player p;
    p.eq.enabled = true;
    p.eq.changed();
    auto heard = playThrough (p, { { a.getFullPathName().toStdString(), 1, 1.0 } }, 20480);
    CHECK (heard.size() >= 20000);
    if (heard.size() < 20000) return;
    double worst = 0;
    for (int i = 0; i < 20000; ++i) worst = std::max (worst, (double) std::abs (heard[(size_t) i] - test::sine (0, i, 48000.0)));
    CHECK (worst < 1e-4);
}

TEST ("player (0042): the output's rate changed in the middle of a song, the song goes on from where it was")
{
    auto a = ramp ("rate-mid.wav", 48000 * 6, 0.0f, 1.0f);
    Player p;
    p.prepareForTest (48000, 512);
    p.deviceForTest();
    p.play ({ a.getFullPathName().toStdString(), 1, 1.0 });
    std::vector<float> l (512), r (512);
    CHECK (test::waitFor ([&] { if (p.position() < 3.0 && p.bufferedFrames() > 512) p.renderForTest (l.data(), r.data(), 512); return p.position() >= 3.0; }, 10000));
    p.prepareForTest (96000, 512);
    CHECK (std::abs (p.position() - 3.0) < 0.02);
    test::waitFor ([&] { p.renderForTest (l.data(), r.data(), 0); return false; }, 400);
    CHECK (std::abs (p.position() - 3.0) < 0.02);
    p.renderForTest (l.data(), r.data(), 512);
    CHECK (std::abs (l[0] - 0.5f) < 0.005f);
}

TEST ("player (0042): the volume turned down and back to 0 dB leaves the sound exactly as it is in the file")
{
    auto a = test::write ("exact.wav", test::fmt ("wav", 24), 48000, 48000 * 3, [] (int c, int i) { return test::sine (c, i, 48000.0); });
    Player p;
    p.prepareForTest (48000, 512);
    p.deviceForTest();
    p.play ({ a.getFullPathName().toStdString(), 1, 1.0 });
    juce::String error;
    auto d = Decoder::open (a.createInputStream(), a.getFileName(), error);
    d->setOutput (0, 2);
    std::vector<float> l (512), r (512), file (1024);
    float worst = 0;
    for (int k = 0; k < 250; ++k)
    {
        CHECK (test::waitFor ([&] { return p.bufferedFrames() >= 512; }));
        if (k == 20) p.volumeDb = -12;
        if (k == 40) p.volumeDb = 0;
        p.renderForTest (l.data(), r.data(), 512);
        d->read (file.data(), 512);
        if (k >= 200) for (size_t i = 0; i < 512; ++i) worst = std::max ({ worst, std::abs (l[i] - file[i * 2]), std::abs (r[i] - file[i * 2 + 1]) });
    }
    CHECK_EQ (worst, 0.0f);
}

// Each song heard at its own rate, whole, with the output changed between them, and only when it's needed (0042).
TEST ("player (0042): songs at other rates are each heard exactly as they are in the file, the output changed between them")
{
    struct Song { int rate, frames, bits; };
    const std::vector<Song> list { { 44100, 50000, 16 }, { 44100, 30000, 24 }, { 96000, 70000, 24 }, { 48000, 40000, 16 }, { 192000, 90000, 24 } };
    std::vector<Player::Item> items;
    std::vector<std::vector<float>> wanted;
    for (size_t k = 0; k < list.size(); ++k)
    {
        const auto s = list[k];
        auto f = test::write ("rates" + juce::String ((int) k) + ".wav", test::fmt ("wav", s.bits), s.rate, s.frames,
                              [s] (int c, int i) { return 0.2f + test::sine (c, i, (double) s.rate) * 0.5f; });
        items.push_back ({ f.getFullPathName().toStdString(), (std::int64_t) k + 1, 1.0 });
        juce::String error;
        auto d = Decoder::open (f.createInputStream(), f.getFileName(), error);
        d->setOutput (0, 2);
        std::vector<float> all ((size_t) s.frames * 2);
        CHECK_EQ (d->read (all.data(), s.frames), s.frames);
        wanted.push_back (std::move (all));
    }
    for (const float crossfade : { 0.0f, 0.3f })
    {
        Player p;
        p.crossfadeSeconds = crossfade;
        p.prepareForTest (48000, 512);
        p.deviceForTest();
        p.setRates ({ 44100, 48000, 96000, 192000 });
        std::vector<float> l (512), r (512);
        std::vector<std::pair<int, std::vector<float>>> heard;   // at each rate, in turn
        std::vector<int> changes;
        size_t next = 1;
        bool ended = false;
        p.play (items[0]);
        const auto end = juce::Time::getMillisecondCounter() + 30000;
        while (! ended && juce::Time::getMillisecondCounter() < end)
        {
            for (auto& e : p.poll())
            {
                if (e.kind == Player::Event::Kind::wantsNext) p.setNext (next < items.size() ? std::optional<Player::Item> (items[next++]) : std::nullopt);
                if (e.kind == Player::Event::Kind::ended) ended = true;
                if (e.kind == Player::Event::Kind::wantsRate)
                {
                    changes.push_back (e.rate);
                    p.prepareForTest (e.rate, 512);
                    p.rateSettled (e.token);
                }
            }
            p.renderForTest (l.data(), r.data(), 512);
            const int rate = (int) p.sampleRate();
            if (heard.empty() || heard.back().first != rate) heard.push_back ({ rate, {} });
            // The silences (before a song, and while the next is waited for) aren't the music's.
            for (size_t i = 0; i < 512; ++i) if (l[i] != 0.0f || r[i] != 0.0f) { heard.back().second.push_back (l[i]); heard.back().second.push_back (r[i]); }
            if (p.bufferedFrames() < 2048) juce::Thread::sleep (1);
        }
        CHECK (ended);
        CHECK (changes == (std::vector<int> { 44100, 96000, 48000, 192000 }));
        std::erase_if (heard, [] (auto& h) { return h.second.empty(); });
        CHECK_EQ (heard.size(), (size_t) 4);
        if (heard.size() != 4) return;
        auto without = [] (std::vector<float> v) { std::vector<float> out; for (size_t i = 0; i < v.size(); i += 2) if (v[i] != 0.0f || v[i + 1] != 0.0f) { out.push_back (v[i]); out.push_back (v[i + 1]); } return out; };
        CHECK (heard[1].second == without (wanted[2]));
        CHECK (heard[2].second == without (wanted[3]));
        CHECK (heard[3].second == without (wanted[4]));
        // The two at one rate still follow on, or are faded across.
        auto both = without (wanted[0]);
        const auto second = without (wanted[1]);
        both.insert (both.end(), second.begin(), second.end());
        if (crossfade == 0.0f) CHECK (heard[0].second == both);
        else CHECK (std::abs ((int) both.size() - (int) heard[0].second.size() - (int) (0.3 * 44100) * 2) < 40);
    }
}

TEST ("player (0014): a crossfade begins when it should, and the song before has faded away by its end")
{
    for (const int frames : { 50000, 51234, 53000, 54321, 60001 })
    {
        auto a = test::write ("fadeA.wav", test::fmt ("wav", 24), 48000, frames, [] (int, int) { return 0.3f; });
        auto b = test::write ("fadeB.wav", test::fmt ("wav", 24), 48000, 48000, [] (int, int) { return 0.00001f; });
        Player p;
        p.crossfadeSeconds = 0.5f;
        auto heard = playThrough (p, { { a.getFullPathName().toStdString(), 1, 1.0 }, { b.getFullPathName().toStdString(), 2, 1.0 } }, 130000);
        CHECK ((int) heard.size() > frames);
        if ((int) heard.size() <= frames) return;
        int begins = 0;
        float jump = 0;
        for (int i = 1000; i < frames; ++i)
        {
            if (begins == 0 && heard[(size_t) i] < 0.2999f) begins = i;
            jump = std::max (jump, std::abs (heard[(size_t) i + 1] - heard[(size_t) i]));
        }
        CHECK (std::abs (begins - (frames - 24000)) < 500);   // (it's a moment before the fade can be seen)
        CHECK (jump < 0.001f);
    }
}
