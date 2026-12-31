/*
    QueueView - the tracks queued to play next, in order (decision 0039):
    drag them into another order, drag tracks in from the playlist, take
    them out, or play one now. It shows Controller::upNext and keeps no
    list of its own; each row is known by the queue's own name for it.
*/

#pragma once

#include "Panels.h"

namespace kp
{

class QueueView : public juce::Component,
                  public juce::DragAndDropTarget,
                  private Controller::Listener,
                  private juce::ListBoxModel
{
public:
    explicit QueueView (Context&);
    ~QueueView() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragMove (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override { dropAt = -1; repaint(); }
    void itemDropped (const SourceDetails&) override;

    juce::ListBox& listForTests() { return list; }

private:
    Context& ctx;
    juce::ListBox list;
    theme::HouseButton clear { "Clear", "Takes everything out of the queue. The playlist goes on after this track." };
    std::vector<std::int64_t> chosen;    // by the queue's names, so they stay chosen as it moves up
    bool updating = false;
    int dropAt = -1;

    void playlistsChanged() override { update(); }
    void libraryChanged() override { update(); }
    void update();
    int rowAt (int y);
    std::int64_t idOf (int row) const;

    int getNumRows() override;
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void selectedRowsChanged (int) override;
    void deleteKeyPressed (int) override;
    void returnKeyPressed (int) override;
    juce::var getDragSourceDescription (const juce::SparseSet<int>&) override;
    juce::String getTooltipForRow (int row) override;
};

} // namespace kp
