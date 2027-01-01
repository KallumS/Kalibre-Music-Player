/*
    DuplicatesView - File > Find Duplicates (decision 0044): the songs the
    library has more than once, in groups, the best copy first. Those ticked
    are moved to the Trash; nothing's ticked until it's asked for.
*/

#pragma once

#include "Dialogs.h"
#include "Duplicates.h"

#include <set>

namespace kp
{

class DuplicatesView : public juce::Component,
                       private Controller::Listener,
                       private juce::ListBoxModel,
                       private juce::Timer
{
public:
    explicit DuplicatesView (Context&);
    ~DuplicatesView() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

    enum class By { song = 1, sound };
    void look (By);
    void tickAllButBest();
    void tick (const std::string& location, bool);
    void trashTicked (bool ask = true);
    bool looking() const { return job != nullptr; }
    juce::String statusText() const;
    // The groups as they're shown: each copy's location, the best first.
    std::vector<std::vector<std::string>> groups;
    const std::set<std::string>& ticked() const { return ticks; }
    juce::ListBox& listForTests() { return list; }

private:
    Context& ctx;
    By by = By::song;
    juce::ComboBox kind;
    juce::ListBox list;
    theme::HouseButton again { "Look Again", "Listens to songs added since" },
                       rest { "Tick All but the Best", "The best of each is the first: lossless before MP3, then the higher quality" },
                       none { "Untick All" }, show { "" }, trash { "" };
    std::set<std::string> ticks;
    struct Row { int group, copy; };    // copy -1: the group's own row
    std::vector<Row> rows;
    std::shared_ptr<Job> job;
    bool stale = false;
    int unheard = 0, unreadable = 0;    // by sound: those not listened to yet, and that couldn't be

    std::vector<const Track*> shownTracks() const;
    void regroup();
    void refresh();
    const std::string* at (int row) const;
    void toggle (int row);

    void libraryChanged() override { stale = true; }
    void timerCallback() override;
    int getNumRows() override { return (int) rows.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void returnKeyPressed (int row) override;
    void selectedRowsChanged (int) override { refresh(); }
    bool keyPressed (const juce::KeyPress&) override;
    juce::String getTooltipForRow (int row) override;
};

} // namespace kp
