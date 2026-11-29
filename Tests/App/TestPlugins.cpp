// The plug-in chain's windows (decision 0022).
#include "AppTestHelpers.h"
#include "Check.h"
#include "Controller.h"
#include "PluginWindows.h"
#include "Theme.h"

using namespace kp;
using namespace juce;

namespace
{
// What happened to the fake plug-ins, in order.
struct Log { int editorsMade = 0, editorsTold = 0, editorsGone = 0; bool goneWithEditorOpen = false; };
Log& log() { static Log l; return l; }

struct PainterEditor : public AudioProcessorEditor
{
    explicit PainterEditor (AudioProcessor& p) : AudioProcessorEditor (p) { setSize (320, 200); ++log().editorsMade; }
    // Told first: the plug-in no longer counts this as its window by the time it goes.
    ~PainterEditor() override { ++log().editorsGone; if (processor.getActiveEditor() != this) ++log().editorsTold; }
    void paint (Graphics& g) override { g.fillAll (Colours::darkblue); }
};

struct Painter : public AudioPluginInstance
{
    explicit Painter (PluginDescription d)
        : AudioPluginInstance (BusesProperties().withInput ("In", AudioChannelSet::stereo()).withOutput ("Out", AudioChannelSet::stereo())), desc (std::move (d)) {}
    // A plug-in let go of while its window is still open: the window is left with nothing behind it.
    ~Painter() override { if (getActiveEditor() != nullptr) log().goneWithEditorOpen = true; }
    void fillInPluginDescription (PluginDescription& d) const override { d = desc; }
    const String getName() const override { return desc.name; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (AudioBuffer<float>&, MidiBuffer&) override {}
    double getTailLengthSeconds() const override { return 0; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    AudioProcessorEditor* createEditor() override { return new PainterEditor (*this); }
    bool hasEditor() const override { return true; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const String getProgramName (int) override { return {}; }
    void changeProgramName (int, const String&) override {}
    void getStateInformation (MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}
    PluginDescription desc;
};

struct FakeFormat : public AudioPluginFormat
{
    String getName() const override { return "Fake"; }
    void findAllTypesForFile (OwnedArray<PluginDescription>&, const String&) override {}
    bool fileMightContainThisPluginType (const String& id) override { return id.startsWith ("fake:"); }
    String getNameOfPluginFromIdentifier (const String& id) override { return id.fromLastOccurrenceOf (":", false, false); }
    bool pluginNeedsRescanning (const PluginDescription&) override { return false; }
    bool doesPluginStillExist (const PluginDescription&) override { return true; }
    bool canScanForPlugins() const override { return false; }
    bool isTrivialToScan() const override { return true; }
    StringArray searchPathsForPlugins (const FileSearchPath&, bool, bool) override { return {}; }
    FileSearchPath getDefaultLocationsToSearch() override { return {}; }
    bool requiresUnblockedMessageThreadDuringCreation (const PluginDescription&) const override { return false; }
    void createPluginInstance (const PluginDescription& d, double, int, PluginCreationCallback cb) override
    {
        cb (std::make_unique<Painter> (d), {});
    }
};

PluginDescription painter (const String& name)
{
    PluginDescription d;
    d.name = name;
    d.pluginFormatName = "Fake";
    d.fileOrIdentifier = "fake:" + name;
    d.uniqueId = d.deprecatedUid = name.hashCode();
    return d;
}
} // namespace

TEST ("plug-ins: a window open on a plug-in is closed, the plug-in told, before a change to the chain lets the plug-in go (0022)")
{
    theme::LookAndFeel look;
    LookAndFeel::setDefaultLookAndFeel (&look);
    log() = {};
    {
        Controller c (test::scratch().getChildFile ("plugin-windows"), false);
        c.plugins.formats.addFormat (std::make_unique<FakeFormat>());
        c.plugins.slots.push_back ({ painter ("Echo"), {}, false });
        c.plugins.slots.push_back ({ painter ("Verb"), {}, false });
        CHECK (c.plugins.apply (c.player).isEmpty());
        auto* chain = c.player.chain();
        CHECK (chain != nullptr && chain->plugins.size() == 2);
        if (chain == nullptr || chain->plugins.size() != 2) return;
        pluginwindows::open (*chain->plugins[0]);
        CHECK_EQ (pluginwindows::openCount(), 1);
        CHECK_EQ (log().editorsMade, 1);

        // Bypass on the other one: the chain is made again, the old plug-ins let go of.
        c.plugins.capture (c.player);
        c.plugins.slots[1].bypassed = true;
        CHECK (c.plugins.apply (c.player).isEmpty());
        test::waitFor ([] { return false; }, 300);
        CHECK (! log().goneWithEditorOpen);
        CHECK_EQ (log().editorsTold, 1);
        CHECK_EQ (log().editorsGone, 1);
        CHECK_EQ (pluginwindows::openCount(), 0);
        // Opened again on the new chain, and the player quit with it open: closed first, then.
        if (auto* now = c.player.chain(); now != nullptr && ! now->plugins.empty()) pluginwindows::open (*now->plugins[0]);
        CHECK_EQ (pluginwindows::openCount(), 1);
    }
    test::waitFor ([] { return false; }, 300);
    CHECK (! log().goneWithEditorOpen);
    CHECK_EQ (log().editorsTold, 2);
    CHECK_EQ (pluginwindows::openCount(), 0);
    LookAndFeel::setDefaultLookAndFeel (nullptr);
}
