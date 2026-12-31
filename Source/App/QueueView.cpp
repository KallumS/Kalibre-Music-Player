#include "QueueView.h"
#include "TitleFormat.h"

namespace kp
{
using namespace juce;

namespace
{
const String queueRows = "kalibre-player-queue";
String u8 (const std::string& s) { return String::fromUTF8 (s.c_str()); }
} // namespace

QueueView::QueueView (Context& x) : ctx (x)
{
    list.setModel (this);
    list.setMultipleSelectionEnabled (true);
    list.setColour (ListBox::backgroundColourId, theme::roll);
    list.setColour (ListBox::outlineColourId, Colours::transparentBlack);
    list.setRowHeight (theme::px (40));
    addAndMakeVisible (list);
    addChildComponent (clear);
    clear.onClick = [this] { ctx.c.clearQueue(); };
    ctx.c.addListener (this);
    update();
}

QueueView::~QueueView() { ctx.c.removeListener (this); }

std::int64_t QueueView::idOf (int row) const
{
    return row >= 0 && row < (int) ctx.c.upNext.size() ? ctx.c.upNext[(size_t) row].id : 0;
}

void QueueView::update()
{
    const ScopedValueSetter<bool> quiet (updating, true);
    list.updateContent();
    SparseSet<int> rows;
    std::vector<std::int64_t> still;
    for (int k = 0; k < getNumRows(); ++k)
        if (std::find (chosen.begin(), chosen.end(), idOf (k)) != chosen.end()) { rows.addRange ({ k, k + 1 }); still.push_back (idOf (k)); }
    chosen = still;
    list.setSelectedRows (rows, dontSendNotification);
    clear.setVisible (getNumRows() > 0);
    list.repaint();
    repaint();
}

void QueueView::paint (Graphics& g)
{
    paintPanel (g, *this, "Queue");
    if (getNumRows() == 0) return;
    double seconds = 0;
    for (auto& q : ctx.c.upNext) seconds += ctx.c.track (q.location).length;
    const int n = getNumRows();
    g.setColour (theme::textSecondary);
    g.setFont (theme::font (theme::smallPoints));
    auto r = getLocalBounds().removeFromTop (headingHeight).withRight (clear.getX() - 6);
    r.removeFromLeft (8 + GlyphArrangement::getStringWidthInt (theme::font (theme::smallPoints, true), "QUEUE") + 12);
    g.drawText (String (n) + (n == 1 ? " track, " : " tracks, ") + u8 (formatTime (seconds)), r, Justification::centredLeft, true);
}

void QueueView::paintOverChildren (Graphics& g)
{
    if (dropAt >= 0)
    {
        const int y = list.getY() + list.getRowPosition (jmin (dropAt, getNumRows()), true).getY();
        g.setColour (theme::accent);
        g.fillRect (list.getX(), jmax (list.getY(), y - 1), list.getWidth(), 2);
    }
    if (getNumRows() == 0)
    {
        g.setColour (theme::textSecondary);
        g.setFont (theme::font());
        g.drawFittedText ("Nothing queued. Drag tracks here from the playlist, or choose some and then Edit > Play Next.",
                          list.getBounds().reduced (16), Justification::centredTop, 5);
    }
}

void QueueView::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop (theme::px (26));
    clear.setBounds (top.removeFromRight (clear.idealWidth() + 4).reduced (2));
    list.setBounds (r);
}

int QueueView::getNumRows() { return (int) ctx.c.upNext.size(); }

void QueueView::paintListBoxItem (int row, Graphics& g, int w, int h, bool selected)
{
    if (row < 0 || row >= getNumRows()) return;
    if (selected) g.fillAll (theme::chosenRow());
    else if (row % 2) g.fillAll (theme::lane);
    const auto& t = ctx.c.track (ctx.c.upNext[(size_t) row].location);
    auto r = Rectangle<int> (w, h).reduced (8, theme::px (3));
    const auto quiet = selected ? theme::text : theme::textSecondary;
    g.setColour (quiet);
    g.setFont (theme::font (theme::smallPoints, true));
    g.drawText (String (row + 1), r.removeFromLeft (theme::px (24)), Justification::centredLeft);
    g.setFont (theme::font (theme::smallPoints));
    g.drawText (u8 (tf::format ("%length%", t)), r.removeFromRight (theme::px (48)), Justification::centredRight);
    auto top = r.removeFromTop (r.getHeight() / 2);
    g.drawText (u8 (tf::format ("[%artist%]", t)), r, Justification::centredLeft, true);
    g.setColour (theme::text);
    g.setFont (theme::font (theme::bodyPoints));
    g.drawText (u8 (tf::format ("%title%", t)), top, Justification::centredLeft, true);
}

String QueueView::getTooltipForRow (int row) { return row >= 0 && row < getNumRows() ? u8 (ctx.c.upNext[(size_t) row].location) : String(); }

void QueueView::listBoxItemDoubleClicked (int row, const MouseEvent&) { ctx.c.playQueued (idOf (row)); }
void QueueView::returnKeyPressed (int row) { ctx.c.playQueued (idOf (row)); }
void QueueView::deleteKeyPressed (int) { ctx.c.removeFromQueue (std::vector<std::int64_t> (chosen)); }

bool QueueView::keyPressed (const KeyPress& k)
{
    // With nothing chosen here, Delete does nothing: it isn't the playlist's.
    return k == KeyPress::deleteKey || k == KeyPress::backspaceKey;
}

void QueueView::selectedRowsChanged (int)
{
    if (updating) return;
    chosen.clear();
    const auto rows = list.getSelectedRows();
    for (int k = 0; k < rows.size(); ++k) chosen.push_back (idOf (rows[k]));
}

void QueueView::listBoxItemClicked (int row, const MouseEvent& e)
{
    if (! e.mods.isPopupMenu()) return;
    if (! list.isRowSelected (row)) list.selectRow (row);
    const auto ids = chosen;
    const auto id = idOf (row);
    PopupMenu m;
    m.addItem ("Play Now", [this, id] { ctx.c.playQueued (id); });
    m.addItem ("Move to the Top", [this, ids] { ctx.c.moveInQueue (ids, 0); });
    m.addItem ("Move to the End", [this, ids] { ctx.c.moveInQueue (ids, (int) ctx.c.upNext.size()); });
    m.addSeparator();
    m.addItem ("Remove from the Queue", [this, ids] { ctx.c.removeFromQueue (ids); });
    m.addItem ("Clear the Queue", [this] { ctx.c.clearQueue(); });
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&list).withMousePosition().withDeletionCheck (*this));
}

//==============================================================================
var QueueView::getDragSourceDescription (const SparseSet<int>&) { return queueRows; }

int QueueView::rowAt (int y)
{
    const int local = y - list.getY();
    if (local < 0) return 0;
    const int row = list.getRowContainingPosition (10, local);
    if (row < 0) return getNumRows();
    const auto bounds = list.getRowPosition (row, true);
    return local - bounds.getY() > bounds.getHeight() / 2 ? row + 1 : row;
}

bool QueueView::isInterestedInDragSource (const SourceDetails& d)
{
    return d.description.toString() == queueRows || d.description.toString() == playlistRows;
}

void QueueView::itemDragMove (const SourceDetails& d) { dropAt = rowAt (d.localPosition.y); repaint(); }

void QueueView::itemDropped (const SourceDetails& d)
{
    const int to = rowAt (d.localPosition.y);
    dropAt = -1;
    if (d.description.toString() == queueRows) ctx.c.moveInQueue (std::vector<std::int64_t> (chosen), to);
    else ctx.c.addToQueue (ctx.c.playlists.active, ctx.c.selected, to);
    repaint();
}

} // namespace kp
