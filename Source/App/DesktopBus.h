/*
    DesktopBus - the player on a Linux desktop's message bus (decision 0045):
    media keys, headphones' buttons and the desktop's own controls play, pause
    and skip, and it's told what's playing.

      DesktopBus      the connection: a socket, read and written on a thread of
                      its own; what's heard is handed to the window's thread
      DesktopPlayer   the Controller as Core/Mpris has it, and its changes told

    Made for Linux, and built on a Mac too, for the tests. No bus, or one
    that goes away: the player does without.
*/

#pragma once

#include "Controller.h"
#include "Mpris.h"

#include <thread>

namespace kp
{

class DesktopBus
{
public:
    // `sockets`: where the bus may be, tried in turn. `name`: what the player's called on it.
    DesktopBus (std::vector<std::string> sockets, std::string name, std::function<void (const dbus::Message&)> heard);
    ~DesktopBus();
    void send (dbus::Message);
    bool ready() const { return named.load(); }     // it's there under a name of its own
    // The desktop's, from what it's told programs.
    static std::vector<std::string> usualPlaces();

private:
    std::vector<std::string> places;
    std::string name;
    std::function<void (const dbus::Message&)> heard;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);
    std::atomic<bool> named { false }, leaving { false };
    std::mutex lock;
    std::string waiting;                            // to be written, once the bus has let the player in
    std::uint32_t serial = 100;                     // (those before are the connection's own)
    bool closed = false;
    int wake[2] { -1, -1 };
    std::thread thread;
    void run();
    void nudge();
};

class DesktopPlayer : private Controller::Listener, private juce::Timer
{
public:
    DesktopPlayer (Controller&, std::vector<std::string> sockets, std::function<void()> raise, std::function<void()> quit);
    ~DesktopPlayer() override;
    bool ready() const { return bus.ready(); }

private:
    Controller& c;
    mpris::Actions actions;
    mpris::State told;
    std::string location;           // the song `told` is about
    double heardAt = 0;             // when its position was last looked at
    juce::File covers;              // the cover of the song playing, as a file the desktop can show
    int cover = 0;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);
    juce::ThreadPool reading { juce::ThreadPoolOptions().withNumberOfThreads (1) };
    DesktopBus bus;

    mpris::State now();
    void update();
    void findCover();
    void playbackChanged() override { update(); }
    void timerCallback() override { update(); }
};

} // namespace kp
