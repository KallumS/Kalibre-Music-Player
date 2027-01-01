// Media keys on Linux: the desktop has them, and hands them on over its message bus (0045).
#include "MediaKeys.h"
#include "DesktopBus.h"
#include "MainComponent.h"

namespace kp::media
{
namespace
{
std::unique_ptr<DesktopPlayer> player;

void raise()
{
    for (int k = juce::TopLevelWindow::getNumTopLevelWindows(); --k >= 0;)
        if (auto* w = dynamic_cast<juce::DocumentWindow*> (juce::TopLevelWindow::getTopLevelWindow (k)); w && dynamic_cast<MainComponent*> (w->getContentComponent()))
        {
            if (w->isMinimised()) w->setMinimised (false);
            w->toFront (true);
        }
}
} // namespace

void install (Controller& c)
{
    player = std::make_unique<DesktopPlayer> (c, DesktopBus::usualPlaces(), [] { raise(); },
                                              [] { juce::MessageManager::callAsync ([] { if (auto* a = juce::JUCEApplicationBase::getInstance()) a->systemRequestedQuit(); }); });
}

void uninstall() { player.reset(); }

} // namespace kp::media
