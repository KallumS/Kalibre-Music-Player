/*
    HistoryView - what's been played, the latest first (decision 0040), from
    Controller::plays: play one again, queue it, or take it out of the list.
    Names are shown as they were when it was played, so a file that's gone
    can still be read here.
*/

#pragma once

#include "Panels.h"

namespace kp
{

class HistoryView : public juce::Component,
                    private Controller::Listener,
                    private juce::ListBoxModel
{
public:
    explicit HistoryView (Context&);
    ~HistoryView() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    juce::ListBox& listForTests() { return list; }
    // When a play was, as it's said now: "14:05", "Yesterday 14:05", "30 Dec 14:05", "30 Dec 2025".
    static juce::String whenText (juce::Time then, juce::Time now);

private:
    Context& ctx;
    juce::ListBox list;
    theme::HouseButton clear { juce::String::fromUTF8 ("Clear\xe2\x80\xa6"), "Forgets the list of what's been played. Play counts stay." };
    std::vector<Plays::Heard> chosen;     // kept chosen as new ones come above them
    bool updating = false;

    void playsChanged() override { update(); }
    void update();
    void askToClear();
    const Plays::Heard* at (int row) const;

    int getNumRows() override;
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void selectedRowsChanged (int) override;
    void deleteKeyPressed (int) override;
    void returnKeyPressed (int row) override;
    juce::String getTooltipForRow (int row) override;
};

} // namespace kp
