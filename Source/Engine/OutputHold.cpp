#include "OutputHold.h"

#if JUCE_MAC
 #include <CoreAudio/CoreAudio.h>
 #include <unistd.h>
#endif

namespace kp
{

#if JUCE_MAC
namespace
{
constexpr auto everything = (AudioObjectID) kAudioObjectSystemObject;

AudioObjectPropertyAddress address (AudioObjectPropertySelector what, AudioObjectPropertyScope scope = kAudioObjectPropertyScopeGlobal)
{
    return { what, scope, kAudioObjectPropertyElementMain };
}

template <typename T>
bool get (AudioObjectID object, AudioObjectPropertySelector what, T& value)
{
    const auto a = address (what);
    UInt32 size = sizeof (T);
    return AudioObjectGetPropertyData (object, &a, 0, nullptr, &size, &value) == noErr && size == sizeof (T);
}

template <typename T>
bool set (AudioObjectID object, AudioObjectPropertySelector what, T value)
{
    const auto a = address (what);
    return AudioObjectSetPropertyData (object, &a, 0, nullptr, sizeof (T), &value) == noErr;
}

juce::String nameOf (AudioObjectID device)
{
    CFStringRef name = nullptr;
    if (! get (device, kAudioDevicePropertyDeviceNameCFString, name) || name == nullptr) return {};
    const auto s = juce::String::fromCFString (name);
    CFRelease (name);
    return s;
}

bool hasOutputs (AudioObjectID device)
{
    const auto a = address (kAudioDevicePropertyStreamConfiguration, kAudioObjectPropertyScopeOutput);
    UInt32 size = 0;
    if (AudioObjectGetPropertyDataSize (device, &a, 0, nullptr, &size) != noErr || size < sizeof (UInt32)) return false;
    juce::HeapBlock<char> data (size, true);
    auto* list = reinterpret_cast<AudioBufferList*> (data.get());
    if (AudioObjectGetPropertyData (device, &a, 0, nullptr, &size, list) != noErr) return false;
    for (UInt32 k = 0; k < list->mNumberBuffers; ++k) if (list->mBuffers[k].mNumberChannels > 0) return true;
    return false;
}

// JUCE gives names, and numbers those that are the same ("USB DAC (2)"): named here as it does.
AudioObjectID find (const juce::String& wanted)
{
    const auto a = address (kAudioHardwarePropertyDevices);
    UInt32 size = 0;
    if (AudioObjectGetPropertyDataSize (everything, &a, 0, nullptr, &size) != noErr) return 0;
    std::vector<AudioObjectID> all (size / sizeof (AudioObjectID));
    if (all.empty() || AudioObjectGetPropertyData (everything, &a, 0, nullptr, &size, all.data()) != noErr) return 0;
    all.resize (size / sizeof (AudioObjectID));
    std::vector<AudioObjectID> outputs;
    juce::StringArray names;
    for (auto d : all)
    {
        const auto name = nameOf (d);
        if (name.startsWith ("_JucePrivateAggregateDevice_") || ! hasOutputs (d)) continue;
        outputs.push_back (d);
        names.add (name);
    }
    names.appendNumbersToDuplicates (false, true);
    const int i = names.indexOf (wanted);
    return i < 0 ? 0 : outputs[(size_t) i];
}
} // namespace

juce::String OutputHold::take (const juce::String& outputName)
{
    release();
    const auto d = find (outputName);
    if (d == 0) return "it can't be found";
    pid_t owner = -1;
    if (! get (d, kAudioDevicePropertyHogMode, owner)) return "it can't be kept to one program";
    if (owner != -1 && owner != getpid()) return "another program is keeping it to itself";
    AudioObjectID main = 0, alerts = 0;
    get (everything, kAudioHardwarePropertyDefaultOutputDevice, main);
    get (everything, kAudioHardwarePropertyDefaultSystemOutputDevice, alerts);
    // (Setting it when it's this program's already would let go of it.)
    if (owner == -1) set (d, kAudioDevicePropertyHogMode, (pid_t) getpid());
    if (! get (d, kAudioDevicePropertyHogMode, owner) || owner != getpid()) return "it can't be kept to one program";
    device = d;
    mainBefore = main;
    alertsBefore = alerts;
    return {};
}

void OutputHold::release()
{
    if (device == 0) return;
    const auto d = (AudioObjectID) std::exchange (device, 0);
    pid_t owner = -1;
    if (get (d, kAudioDevicePropertyHogMode, owner) && owner == getpid()) set (d, kAudioDevicePropertyHogMode, (pid_t) -1);
    // Only what was this output, and was moved from it, is put back.
    AudioObjectID now = 0;
    if (mainBefore == d && get (everything, kAudioHardwarePropertyDefaultOutputDevice, now) && now != d)
        set (everything, kAudioHardwarePropertyDefaultOutputDevice, d);
    if (alertsBefore == d && get (everything, kAudioHardwarePropertyDefaultSystemOutputDevice, now) && now != d)
        set (everything, kAudioHardwarePropertyDefaultSystemOutputDevice, d);
}
#else
juce::String OutputHold::take (const juce::String&) { return "it can't be kept to one program"; }
void OutputHold::release() {}
#endif

} // namespace kp
