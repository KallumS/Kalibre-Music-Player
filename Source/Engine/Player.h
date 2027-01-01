/*
    Player - plays tracks, one after another without a gap (decision 0014).

    A decoding thread reads tracks ahead into a second of sound at the
    device's rate; the audio thread plays from it. When a track ends the
    next is already open, so the first sample of the next follows the last
    of this one: gapless. With crossfade on, the next starts that many
    seconds before this one ends, and they're faded across.

    The window says what plays (play) and, as each track starts decoding,
    what comes after it (setNext): it's told through events (poll()) that a
    track wants its next, that a track became the one heard, and that the
    end was reached. ReplayGain is applied per track as it's decoded; a
    gain learned late (scanned on the fly) is faded to.

    Given the output's rates (setRates), each song is played at its own
    (0042): one whose rate isn't the output's is held until the song before
    has been heard to its end, the window is asked to change the output
    (Event::wantsRate), and it begins when the window has answered.

    After decoding, on the audio thread: the equaliser, plug-ins and the
    volume (Dsp.h), then the meters' taps.
*/

#pragma once

#include "Decoder.h"
#include "Dsp.h"

#include <juce_audio_devices/juce_audio_devices.h>

#include <deque>
#include <mutex>
#include <optional>

namespace kp
{

class Player : public juce::AudioIODeviceCallback, private juce::Thread
{
public:
    Player();
    ~Player() override;

    struct Item
    {
        std::string location;
        std::int64_t token = 0;   // the window's name for this play of it (a place in a playlist)
        double gain = 1.0;        // ReplayGain, linear
    };

    // Starts playing an item now (what was playing stops).
    void play (const Item&);
    // What comes after the item that last asked (Event::wantsNext); nothing ends playback after it.
    // Asked again before then, the newer answer takes the older one's place.
    void setNext (std::optional<Item>);
    // Nothing follows this one (the one heard), even if what does is already being read (0035).
    void endAfter (std::int64_t token);
    void stop();
    void pause (bool);
    bool isPaused() const { return paused.load(); }
    bool isPlaying() const;   // something is loaded (paused or not)
    void seek (double seconds);   // one that can't be done says so (Event::cantSeek), and the sound goes on
    // A gain learned after the item was queued.
    void setGain (std::int64_t token, double gain);

    // The rates the output can be changed to; none: everything's converted to the one it has (0042).
    void setRates (std::vector<int>);
    // The answer to Event::wantsRate, whether the output could be changed or not.
    void rateSettled (std::int64_t token);

    // What's heard now.
    std::int64_t currentToken() const;
    double position() const;
    double length() const;
    // Seconds of music sent out so far: not pauses, nor what a move in the song passed over (0040).
    double secondsHeard() const { return sent.load(); }

    struct Event
    {
        // failed: it can't be opened. cutShort: its reading stopped partway (its drive gone); what
        // follows it plays, as at an end (0038).
        enum class Kind { started, wantsNext, ended, failed, cutShort, cantSeek, wantsRate } kind;
        std::int64_t token = 0;
        std::string location, error;
        int rate = 0;             // wantsRate
    };
    // The events since last asked (the window's thread, a few times a second).
    std::vector<Event> poll();

    // Settings, read as the sound is made.
    std::atomic<float> volumeDb { 0 };
    std::atomic<bool> muted { false };
    std::atomic<float> crossfadeSeconds { 0 };   // 0: gapless
    Equalizer eq;
    ScopeTap scope;
    LevelTap levels;
    loudness::Meter loudness;
    std::atomic<bool> resetLoudness { false };   // the window asks; the audio thread does it

    // A new chain of plug-ins (prepared already); the old one is handed back when the audio thread lets go of it.
    void setChain (std::unique_ptr<PluginChain>);
    std::unique_ptr<PluginChain> takeRetiredChain();
    PluginChain* chain() const { return current.load(); }   // the window may look, not change
    double sampleRate() const { return deviceRate.load(); }
    int blockSize() const { return deviceBlock.load(); }

    // AudioIODeviceCallback
    void audioDeviceIOCallbackWithContext (const float* const*, int, float* const*, int, int, const juce::AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart (juce::AudioIODevice*) override;
    void audioDeviceStopped() override;

    // For tests: runs the audio thread's work without a device.
    void renderForTest (float* left, float* right, int frames);
    void prepareForTest (double rate, int block);
    int bufferedFrames() const { return fifo.getNumReady(); }
    // The tests' listener reads as a device does: the buffer is emptied where it's read, never on the decoding thread.
    void deviceForTest() { callbackRunning = true; }

private:
    // Commands to the decoding thread.
    struct Command
    {
        enum class Kind { play, next, clearNext, endAfter, stop, seek, gain, rate, rates, settled } kind;
        Item item;
        double seconds = 0;
        std::vector<int> rates {};
    };
    std::mutex commandLock;
    std::deque<Command> commands;
    void send (Command);

    // What the decoding thread has open.
    struct Slot
    {
        Item item;
        std::unique_ptr<Decoder> decoder;
        double gain = 1.0, targetGain = 1.0;
        double length = 0;
        bool toldCutShort = false;
    };
    std::unique_ptr<Slot> now, after;
    std::optional<Item> nextItem;
    bool nextAsked = false, streamEnded = false;
    double crossfadeAt = -1;           // frames into the crossfade, -1 when none
    double decodeRate = 48000;
    std::vector<int> rates;            // what the output can be changed to, if it's to be
    bool holding = false, rateAsked = false;   // `now` waits for the output to change; the window's been asked
    double rateHeldAt = 0;             // the output's as it was asked
    int silence = 0;                   // frames still to be written before the song: an output changing its rate can miss its start

    // The sound between the threads: interleaved stereo.
    static constexpr int fifoFrames = 48000 * 8;   // filled to three quarters of a second, at any rate to 384 kHz
    juce::AbstractFifo fifo { fifoFrames };
    std::vector<float> fifoData;
    std::atomic<std::int64_t> writtenFrames { 0 }, readFrames { 0 };
    std::int64_t heldAt = -1;               // what's heard as the buffer's emptied, or -1 (with segmentLock)
    std::int64_t heardFrames() const { return heldAt >= 0 ? heldAt : readFrames.load(); }
    std::atomic<int> flushAsked { 0 }, flushDone { 0 };
    std::atomic<std::int64_t> endAt { -1 };         // the stream ends when this has been read
    std::atomic<bool> paused { false }, active { false }, callbackRunning { false };
    std::atomic<double> deviceRate { 48000 };
    std::atomic<double> sent { 0 };                 // (only the audio thread writes it)
    std::atomic<int> deviceBlock { 512 }, deviceLatency { 0 };
    std::atomic<int> quiet { 0 };                   // frames sent out since the last of the music

    // Where each track starts in the stream (decoding thread and window only).
    struct Segment { std::int64_t startFrame; std::int64_t token; double startSeconds, length; std::string location; double rate; };
    mutable std::mutex segmentLock;
    std::deque<Segment> segments;
    std::int64_t lastStartedToken = 0;
    bool endedSent = true;

    std::mutex eventLock;
    std::vector<Event> events;
    void post (Event);

    // Plug-ins.
    std::atomic<PluginChain*> current { nullptr }, pending { nullptr }, retired { nullptr };
    juce::AudioBuffer<float> chainBuffer;
    juce::MidiBuffer midi;

    // The audio thread's own.
    std::vector<float> left, right;
    float fade = 1.0f;        // 0..1, for pausing without a click
    float volumeNow = 1.0f;

    void run() override;
    bool openSlot (const Item&, std::unique_ptr<Slot>&);
    void flush();
    void handle (const Command&);
    void goOnWith (const Item&);            // after the end was reached, but before it's heard
    void tellIfCutShort (Slot&);
    double rateFor (const Slot&) const;     // the output's, for this song
    void holdForRate();                     // `now` waits, if its rate isn't the output's
    bool drained() const;                   // all that was written has been heard
    void write (const float* interleaved, int frames);
    int decode (float* out, int frames);    // interleaved stereo
    void addSegment (const Slot&, std::int64_t at, double startSeconds);
    void process (float* l, float* r, int frames);
};

} // namespace kp
