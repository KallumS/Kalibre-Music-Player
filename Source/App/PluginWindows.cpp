#include "PluginWindows.h"
#include "Theme.h"
#include "XErrors.h"

namespace kp::pluginwindows
{
using namespace juce;

namespace
{
// A plug-in's window. Its editor is the plug-in's: closed with the plug-in told first
// (Kalibre's 0056: a plug-in not told kept thinking its window was open, and the next
// came up blank), and always before the plug-in itself goes (0022).
struct PluginWindow : public DocumentWindow
{
    explicit PluginWindow (AudioPluginInstance& p) : DocumentWindow (p.getName(), theme::ground, DocumentWindow::closeButton)
    {
        setUsingNativeTitleBar (true);
        // On the screen first: a plug-in measures the window it's put in (Kalibre's 0110).
        centreWithSize (400, 300);
        setVisible (true);
        if (auto* old = p.getActiveEditor()) { p.editorBeingDeleted (old); delete old; }
        editor.reset (p.createEditorAndMakeActive());
        if (editor == nullptr) editor.reset (new GenericAudioProcessorEditor (p));
        setContentNonOwned (editor.get(), true);
        centreWithSize (getWidth(), getHeight());
        keepXErrorsQuiet();   // the plug-in's own JUCE may have put its handler in place (Linux, 0023)
    }
    ~PluginWindow() override { closeEditor(); }

    void closeEditor()
    {
        if (editor == nullptr) return;
        clearContentComponent();
        editor->processor.editorBeingDeleted (editor.get());
        editor.reset();
    }
    // Closed: the plug-in's window goes now, the window itself a moment later.
    void retire()
    {
        closeEditor();
        setVisible (false);
        MessageManager::callAsync ([w = SafePointer<PluginWindow> (this)] { delete w.getComponent(); });
    }
    void closeButtonPressed() override { retire(); }
    AudioProcessor* plugin() const { return editor != nullptr ? &editor->processor : nullptr; }

    std::unique_ptr<AudioProcessorEditor> editor;
};

std::vector<Component::SafePointer<PluginWindow>>& all()
{
    static std::vector<Component::SafePointer<PluginWindow>> windows;
    return windows;
}

void tidy()
{
    auto& w = all();
    w.erase (std::remove_if (w.begin(), w.end(), [] (auto& s) { return s == nullptr || s->editor == nullptr; }), w.end());
}
} // namespace

void open (AudioPluginInstance& p)
{
    tidy();
    for (auto& w : all())
        if (w->plugin() == &p) { w->toFront (true); return; }   // one window a plug-in
    all().push_back (new PluginWindow (p));
}

void closeAll()
{
    for (auto& w : all())
        if (w != nullptr) w->retire();
    all().clear();
}

int openCount()
{
    tidy();
    return (int) all().size();
}

} // namespace kp::pluginwindows
