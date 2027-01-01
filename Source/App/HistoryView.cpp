#include "HistoryView.h"

namespace kp
{
using namespace juce;

namespace
{
String u8 (const std::string& s) { return String::fromUTF8 (s.c_str()); }
bool same (const Plays::Heard& a, const Plays::Heard& b) { return a.when == b.when && a.location == b.location; }
} // namespace

HistoryView::HistoryView (Context& x) : ctx (x)
{
    list.setModel (this);
    list.setMultipleSelectionEnabled (true);
    list.setColour (ListBox::backgroundColourId, theme::roll);
    list.setColour (ListBox::outlineColourId, Colours::transparentBlack);
    list.setRowHeight (theme::px (40));
    addAndMakeVisible (list);
    addChildComponent (clear);
    clear.onClick = [this] { askToClear(); };
    ctx.c.addListener (this);
    update();
}

HistoryView::~HistoryView() { ctx.c.removeListener (this); }

const Plays::Heard* HistoryView::at (int row) const
{
    const auto& h = ctx.c.plays.history();
    return row >= 0 && row < (int) h.size() ? &h[h.size() - 1 - (size_t) row] : nullptr;
}

void HistoryView::update()
{
    const ScopedValueSetter<bool> quiet (updating, true);
    list.updateContent();
    SparseSet<int> rows;
    if (! chosen.empty())
        for (int k = 0; k < getNumRows(); ++k)
            if (std::any_of (chosen.begin(), chosen.end(), [&] (const Plays::Heard& h) { return same (h, *at (k)); })) rows.addRange ({ k, k + 1 });
    list.setSelectedRows (rows, dontSendNotification);
    clear.setVisible (getNumRows() > 0);
    list.repaint();
    repaint();
}

void HistoryView::paint (Graphics& g)
{
    paintPanel (g, *this, "History");
    const int n = getNumRows();
    if (n == 0) return;
    g.setColour (theme::textSecondary);
    g.setFont (theme::font (theme::smallPoints));
    auto r = getLocalBounds().removeFromTop (headingHeight).withRight (clear.getX() - 6);
    r.removeFromLeft (8 + GlyphArrangement::getStringWidthInt (theme::font (theme::smallPoints, true), "HISTORY") + 12);
    g.drawText (String (n) + (n == 1 ? " play" : " plays"), r, Justification::centredLeft, true);
}

void HistoryView::paintOverChildren (Graphics& g)
{
    if (getNumRows() > 0) return;
    g.setColour (theme::textSecondary);
    g.setFont (theme::font());
    g.drawFittedText (ctx.c.countingPlays() ? "Nothing played yet. A song is listed once half of it has been heard."
                                            : "Plays aren't being counted. Turn it on in Preferences > Library.",
                      list.getBounds().reduced (16), Justification::centredTop, 5);
}

void HistoryView::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop (theme::px (26));
    clear.setBounds (top.removeFromRight (clear.idealWidth() + 4).reduced (2));
    list.setBounds (r);
}

int HistoryView::getNumRows() { return (int) ctx.c.plays.history().size(); }

String HistoryView::whenText (Time then, Time now)
{
    const auto clock = then.formatted ("%H:%M");
    auto isDay = [&then] (Time t) { return t.getYear() == then.getYear() && t.getDayOfYear() == then.getDayOfYear(); };
    if (isDay (now)) return clock;
    if (isDay (Time (now.getYear(), now.getMonth(), now.getDayOfMonth(), 12, 0) - RelativeTime::days (1))) return "Yesterday " + clock;
    const auto day = String (then.getDayOfMonth()) + " " + then.getMonthName (true);
    return then.getYear() == now.getYear() ? day + " " + clock : day + " " + String (then.getYear());
}

void HistoryView::paintListBoxItem (int row, Graphics& g, int w, int h, bool selected)
{
    const auto* it = at (row);
    if (! it) return;
    if (selected) g.fillAll (theme::chosenRow());
    else if (row % 2) g.fillAll (theme::lane);
    auto r = Rectangle<int> (w, h).reduced (8, theme::px (3));
    g.setColour (selected ? theme::text : theme::textSecondary);
    g.setFont (theme::font (theme::smallPoints));
    const auto when = whenText (Time (it->when), Time::getCurrentTime());
    g.drawText (when, r.removeFromRight (GlyphArrangement::getStringWidthInt (g.getCurrentFont(), when) + 4), Justification::centredRight);
    r.removeFromRight (8);
    auto top = r.removeFromTop (r.getHeight() / 2);
    g.drawText (u8 (it->artist), r, Justification::centredLeft, true);
    g.setColour (theme::text);
    g.setFont (theme::font (theme::bodyPoints));
    g.drawText (u8 (it->title), top, Justification::centredLeft, true);
}

String HistoryView::getTooltipForRow (int row) { const auto* h = at (row); return h ? u8 (h->location) : String(); }

void HistoryView::listBoxItemDoubleClicked (int row, const MouseEvent&) { returnKeyPressed (row); }
void HistoryView::returnKeyPressed (int row) { if (const auto* h = at (row)) ctx.c.playAgain (std::string (h->location)); }
void HistoryView::deleteKeyPressed (int) { ctx.c.removeFromHistory (std::vector<Plays::Heard> (chosen)); }

bool HistoryView::keyPressed (const KeyPress& k)
{
    // With nothing chosen here, Delete does nothing: it isn't the playlist's.
    return k == KeyPress::deleteKey || k == KeyPress::backspaceKey;
}

void HistoryView::selectedRowsChanged (int)
{
    if (updating) return;
    chosen.clear();
    const auto rows = list.getSelectedRows();
    for (int k = 0; k < rows.size(); ++k) if (const auto* h = at (rows[k])) chosen.push_back (*h);
}

void HistoryView::listBoxItemClicked (int row, const MouseEvent& e)
{
    if (! e.mods.isPopupMenu() || at (row) == nullptr) return;
    if (! list.isRowSelected (row)) list.selectRow (row);
    const auto those = chosen;
    const auto one = at (row)->location;
    std::vector<std::string> locations;
    for (auto& h : those) if (std::find (locations.begin(), locations.end(), h.location) == locations.end()) locations.push_back (h.location);
    PopupMenu m;
    m.addItem ("Play Now", [this, one] { ctx.c.playAgain (one); });
    m.addItem ("Play Next", [this, locations] { ctx.c.queueAgain (locations); });
    m.addItem ("Add to the Playlist Shown", [this, locations] { ctx.c.addLocations (ctx.c.playlists.active, locations); });
    m.addSeparator();
    m.addItem ("Remove from the History", [this, those] { ctx.c.removeFromHistory (those); });
    m.addItem (String::fromUTF8 ("Clear the History\xe2\x80\xa6"), [this] { askToClear(); });
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&list).withMousePosition().withDeletionCheck (*this));
}

void HistoryView::askToClear()
{
    auto* w = new AlertWindow ("Clear the History?", "The list of what's been played is emptied. Play counts stay. This can't be undone.", MessageBoxIconType::NoIcon);
    w->addButton ("Clear", 1);
    w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    auto* c = &ctx.c;
    ui::present (w, ModalCallbackFunction::create ([c] (int r) { if (r == 1) c->clearHistory(); }), true);
}

} // namespace kp
