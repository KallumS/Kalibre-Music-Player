#include "DuplicatesView.h"
#include "Jobs.h"
#include "Platform.h"
#include "Sources.h"

namespace kp
{
using namespace juce;

namespace
{
String u8 (const std::string& s) { return String::fromUTF8 (s.c_str()); }
const String dot = String::fromUTF8 ("  \xc2\xb7  ");

String sizeText (std::int64_t bytes)
{
    const double mb = (double) bytes / (1024.0 * 1024.0);
    return mb >= 1024.0 ? String (mb / 1024.0, 1) + " GB" : String (mb, mb < 10 ? 1 : 0) + " MB";
}

String quality (const Track& t)
{
    StringArray s { u8 (t.codec) };
    if (t.bitsPerSample > 0) s.add (String (t.bitsPerSample) + "-bit");
    else if (t.bitrate > 0) s.add (String (t.bitrate) + " kb/s");
    if (t.sampleRate > 0) s.add (String (t.sampleRate / 1000.0, 1) + " kHz");
    s.removeEmptyStrings();
    return s.joinIntoString (" ");
}
// A folder, its beginning left out if it's too wide: its end is what tells two copies apart.
String folderText (const String& path, const Font& font, int width)
{
    String s = path;
    for (int from = 0; GlyphArrangement::getStringWidthInt (font, s) > width;)
    {
        const int next = path.indexOfAnyOf ("/\\", from + 1);
        if (next < 0) break;
        from = next;
        s = String::fromUTF8 ("\xe2\x80\xa6") + path.substring (from);
    }
    return s;
}
String many (int n, const char* one, const char* more) { return String (n) + " " + (n == 1 ? one : more); }
} // namespace

DuplicatesView::DuplicatesView (Context& x) : ctx (x)
{
    kind.addItem ("Same Song: title, artist and length", (int) By::song);
    kind.addItem ("Same Sound: to the last sample, whatever the tags", (int) By::sound);
    kind.onChange = [this] { look ((By) kind.getSelectedId()); };
    list.setModel (this);
    list.setColour (ListBox::backgroundColourId, theme::roll);
    list.setRowHeight (theme::px (40));
    for (auto* c : std::initializer_list<Component*> { &kind, &list, &rest, &none, &show, &trash }) addAndMakeVisible (c);
    addChildComponent (again);
    show.setButtonText (platform::words().showInFiles);
    again.onClick = [this] { look (by); };
    rest.onClick = [this] { tickAllButBest(); };
    none.onClick = [this] { ticks.clear(); refresh(); };
    show.onClick = [this] { if (auto* l = at (list.getSelectedRow())) sources::fileOf (*l).revealToUser(); };
    trash.onClick = [this] { trashTicked(); };
    ctx.c.addListener (this);
    kind.setSelectedId ((int) By::song, dontSendNotification);
    look (By::song);
    startTimerHz (4);
}

DuplicatesView::~DuplicatesView()
{
    if (job) job->cancelled = true;
    ctx.c.removeListener (this);
}

std::vector<const Track*> DuplicatesView::shownTracks() const
{
    std::vector<const Track*> out;
    for (auto& t : ctx.c.library.tracks()) if (! ctx.c.library.isAway (t.location)) out.push_back (&t);
    return out;
}

void DuplicatesView::look (By how)
{
    if (job) job->cancelled = true;
    job = nullptr;
    by = how;
    kind.setSelectedId ((int) by, dontSendNotification);
    ticks.clear();
    unreadable = 0;
    if (by == By::sound)
    {
        // Those heard before, and not changed since, needn't be again.
        struct Found { std::string location, key, print; };
        auto found = std::make_shared<std::vector<Found>>();
        for (auto* t : duplicates::worthHearing (shownTracks()))
            if (const auto key = Controller::printKey (*t); ! ctx.c.soundPrints.count (key)) found->push_back ({ t->location, key, {} });
        if (! found->empty())
            job = ctx.c.jobs.run ("Comparing songs", (int) found->size(),
                [found] (int i, Job& j)
                {
                    auto& f = (*found)[(size_t) i];
                    String error;
                    if (! soundPrint (f.location, f.print, error, &j.cancelled) && error != "stopped") j.addError (u8 (location::fileName (f.location)) + ": " + error);
                },
                [safe = SafePointer<DuplicatesView> (this), c = &ctx.c, found] (Job& j)
                {
                    for (auto& f : *found) if (! f.print.empty()) c->soundPrints[f.key] = f.print;
                    if (safe == nullptr || safe->job.get() != &j) return;
                    safe->job = nullptr;
                    safe->unreadable = j.errorsSoFar().size();
                    safe->regroup();
                });
    }
    regroup();
}

void DuplicatesView::regroup()
{
    stale = false;
    const auto tracks = shownTracks();
    std::vector<duplicates::Group> made;
    unheard = 0;
    if (by == By::song) made = duplicates::bySong (tracks);
    else
    {
        std::unordered_map<std::string, std::string> prints;
        for (auto* t : duplicates::worthHearing (tracks))
        {
            auto it = ctx.c.soundPrints.find (Controller::printKey (*t));
            if (it != ctx.c.soundPrints.end()) prints[t->location] = it->second; else ++unheard;
        }
        made = duplicates::bySound (tracks, prints);
    }
    groups.clear();
    std::set<std::string> here;
    for (auto& g : made)
    {
        groups.emplace_back();
        for (auto* t : g) { groups.back().push_back (t->location); here.insert (t->location); }
    }
    std::erase_if (ticks, [&] (const std::string& l) { return ! here.count (l); });
    rows.clear();
    for (int g = 0; g < (int) groups.size(); ++g)
        for (int k = -1; k < (int) groups[(size_t) g].size(); ++k) rows.push_back ({ g, k });
    list.updateContent();
    refresh();
}

void DuplicatesView::timerCallback()
{
    if (stale && ! ctx.c.scanning() && ! job) regroup();
    if (job) repaint();
}

const std::string* DuplicatesView::at (int row) const
{
    if (row < 0 || row >= (int) rows.size() || rows[(size_t) row].copy < 0) return nullptr;
    return &groups[(size_t) rows[(size_t) row].group][(size_t) rows[(size_t) row].copy];
}

void DuplicatesView::refresh()
{
    const int n = (int) ticks.size();
    trash.setButtonText ("Move to " + String (platform::words().trash).fromFirstOccurrenceOf ("the ", false, false) + (n > 0 ? " (" + String (n) + ")" : String()) + String::fromUTF8 ("\xe2\x80\xa6"));
    trash.setEnabled (n > 0);
    none.setEnabled (n > 0);
    rest.setEnabled (! groups.empty());
    show.setEnabled (at (list.getSelectedRow()) != nullptr);
    again.setVisible (by == By::sound && ! job && unheard > unreadable);
    resized();
    list.repaint();
    repaint();
}

void DuplicatesView::tick (const std::string& l, bool on)
{
    if (on) ticks.insert (l); else ticks.erase (l);
    refresh();
}

void DuplicatesView::tickAllButBest()
{
    ticks.clear();
    for (auto& g : groups)
        for (size_t k = 1; k < g.size(); ++k) if (! location::isArchive (g[k])) ticks.insert (g[k]);
    refresh();
}

void DuplicatesView::toggle (int row)
{
    const auto* l = at (row);
    if (! l) return;
    if (location::isArchive (*l)) { ctx.c.say ("Files in archives can't be moved to " + String (platform::words().trash) + "."); return; }
    tick (std::string (*l), ! ticks.count (*l));
}

void DuplicatesView::trashTicked (bool ask)
{
    std::vector<Controller::Copy> those;
    int noneLeft = 0;
    std::int64_t bytes = 0;
    for (auto& g : groups)
    {
        const auto kept = std::find_if (g.begin(), g.end(), [this] (const std::string& l) { return ! ticks.count (l); });
        if (kept == g.end()) ++noneLeft;
        for (auto& l : g)
            if (const auto* t = ticks.count (l) ? ctx.c.library.find (l) : nullptr)
            {
                those.push_back ({ l, kept == g.end() ? std::string() : *kept, t->fileSize, t->modified });
                bytes += t->fileSize;
            }
    }
    if (those.empty()) return;
    const String bin (platform::words().trash);
    auto go = [safe = SafePointer<DuplicatesView> (this), c = &ctx.c, those]
    {
        c->trashCopies (those);
        if (safe != nullptr) safe->regroup();
    };
    if (! ask) { go(); return; }
    String m = many ((int) those.size(), "file", "files") + ", " + sizeText (bytes) + ". Playlists and play counts go over to the copy that's kept.";
    if (noneLeft > 0) m << "\n\nEvery copy of " << many (noneLeft, "song", "songs") << " is ticked: none would be left.";
    auto* w = new AlertWindow ("Move to " + bin + "?", m, MessageBoxIconType::NoIcon);
    w->addButton ("Move to " + bin.fromFirstOccurrenceOf ("the ", false, false), 1);
    w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    ui::present (w, ModalCallbackFunction::create ([go] (int r) { if (r == 1) go(); }), true);
}

String DuplicatesView::statusText() const
{
    if (job) return "Listening to " + String (jmin (job->total, job->done.load() + 1)) + " of " + many (job->total, "song", "songs") + String::fromUTF8 ("\xe2\x80\xa6");
    String s;
    if (groups.empty()) s = "No duplicates found.";
    else
    {
        int extra = 0;
        for (auto& g : groups) extra += (int) g.size() - 1;
        s = many ((int) groups.size(), "song", "songs") + ", " + many (extra, "extra copy", "extra copies") + ".";
    }
    if (by == By::sound && unreadable > 0) s << " " << many (unreadable, "file", "files") << " couldn't be read.";
    return s;
}

void DuplicatesView::paint (Graphics& g)
{
    g.fillAll (theme::ground);
    g.setColour (theme::textSecondary);
    g.setFont (theme::font (theme::smallPoints));
    g.drawText (statusText(), getLocalBounds().reduced (12).removeFromTop (theme::px (28)).withTrimmedLeft (kind.getWidth() + 12).withTrimmedRight (again.isVisible() ? again.getWidth() + 8 : 0),
                Justification::centredLeft, true);
}

void DuplicatesView::paintOverChildren (Graphics& g)
{
    if (! groups.empty() || job) return;
    g.setColour (theme::textSecondary);
    g.setFont (theme::font());
    g.drawFittedText (ctx.c.library.size() == 0 ? "The library is empty. Add a folder in Preferences > Library."
                      : ctx.c.library.shown() == 0 ? "The library's folders aren't there now. Connect their drive to look through them."
                      : by == By::song ? "No two songs in the library have the same title, artist and length."
                                       : "No two songs in the library sound exactly the same.",
                      list.getBounds().reduced (16), Justification::centred, 3);
}

void DuplicatesView::resized()
{
    auto r = getLocalBounds().reduced (12);
    auto top = r.removeFromTop (theme::px (28));
    kind.setBounds (top.removeFromLeft (theme::px (340)));
    if (again.isVisible()) again.setBounds (top.removeFromRight (again.idealWidth()));
    r.removeFromTop (8);
    auto bottom = r.removeFromBottom (theme::px (30));
    r.removeFromBottom (8);
    trash.setBounds (bottom.removeFromRight (trash.idealWidth()));
    for (auto* b : { &rest, &none, &show }) { b->setBounds (bottom.removeFromLeft (b->idealWidth())); bottom.removeFromLeft (8); }
    list.setBounds (r);
}

void DuplicatesView::paintListBoxItem (int row, Graphics& g, int w, int h, bool selected)
{
    if (row < 0 || row >= (int) rows.size()) return;
    const auto [group, copy] = rows[(size_t) row];
    const auto& copies = groups[(size_t) group];
    auto r = Rectangle<int> (w, h).reduced (8, theme::px (3));
    if (copy < 0)
    {
        g.fillAll (theme::lane);
        const auto* t = ctx.c.library.find (copies.front());
        String name = t ? u8 (t->first ("title")) : String();
        if (name.isEmpty()) name = u8 (location::fileName (copies.front()));
        else if (const auto artist = u8 (t->joined ("artist")); artist.isNotEmpty()) name << dot << artist;
        g.setColour (theme::textSecondary);
        g.setFont (theme::font (theme::smallPoints));
        g.drawText (many ((int) copies.size(), "copy", "copies"), r.removeFromRight (theme::px (70)), Justification::centredRight);
        g.setColour (theme::text);
        g.setFont (theme::font (theme::bodyPoints, true));
        g.drawText (name, r, Justification::centredLeft, true);
        return;
    }
    if (selected) g.fillAll (theme::chosenRow());
    const auto& l = copies[(size_t) copy];
    const auto box = r.removeFromLeft (theme::px (26));
    if (! location::isArchive (l))
        getLookAndFeel().drawTickBox (g, *this, (float) box.getX(), (float) box.getCentreY() - theme::px (8), (float) theme::px (16), (float) theme::px (16), ticks.count (l) > 0, true, false, false);
    const auto* t = ctx.c.library.find (l);
    g.setFont (theme::font (theme::smallPoints));
    g.setColour (selected ? theme::text : theme::textSecondary);
    if (t)
    {
        auto side = r.removeFromRight (theme::px (230));
        g.drawText (quality (*t) + (copy == 0 ? dot + "Best" : String()), side.removeFromTop (side.getHeight() / 2), Justification::centredRight, true);
        g.drawText (u8 (formatTime (t->length)) + dot + sizeText (t->fileSize), side, Justification::centredRight, true);
        r.removeFromRight (8);
    }
    auto top = r.removeFromTop (r.getHeight() / 2);
    g.drawText (folderText (u8 (location::directory (l)), g.getCurrentFont(), r.getWidth()), r, Justification::centredLeft, true);
    g.setColour (theme::text);
    g.setFont (theme::font (theme::bodyPoints));
    g.drawText (u8 (location::fileName (l)), top, Justification::centredLeft, true);
}

String DuplicatesView::getTooltipForRow (int row) { const auto* l = at (row); return l ? u8 (*l) : String(); }

void DuplicatesView::listBoxItemClicked (int row, const MouseEvent& e)
{
    const auto* l = at (row);
    if (! l) return;
    if (! e.mods.isPopupMenu())
    {
        if (e.getEventRelativeTo (&list).x < 8 + theme::px (26)) toggle (row);
        return;
    }
    const auto one = *l;
    PopupMenu m;
    m.addItem ("Play Now", [this, one] { ctx.c.playAgain (one); });
    m.addItem ("Add to the Playlist Shown", [this, one] { ctx.c.addLocations (ctx.c.playlists.active, { one }); });
    m.addItem (String::fromUTF8 ("Edit Tags\xe2\x80\xa6"), [this, one] { dialogs::tagEditor (ctx, { one }); });
    m.addItem (platform::words().showInFiles, [one] { sources::fileOf (one).revealToUser(); });
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&list).withMousePosition().withDeletionCheck (*this));
}

void DuplicatesView::listBoxItemDoubleClicked (int row, const MouseEvent& e)
{
    if (e.getEventRelativeTo (&list).x >= 8 + theme::px (26)) returnKeyPressed (row);
}
void DuplicatesView::returnKeyPressed (int row) { if (const auto* l = at (row)) ctx.c.playAgain (std::string (*l)); }

bool DuplicatesView::keyPressed (const KeyPress& k)
{
    if (k != KeyPress::spaceKey) return false;
    toggle (list.getSelectedRow());
    return true;
}

namespace dialogs
{
void findDuplicates (Context& ctx)
{
    static Component::SafePointer<Component> shown;
    if (shown != nullptr)
    {
        if (auto* w = shown->findParentComponentOfClass<DocumentWindow>()) w->toFront (true);
        return;
    }
    auto view = std::make_unique<DuplicatesView> (ctx);
    shown = view.get();
    open ("Find Duplicates", std::move (view), 820, 600, true, 700, 320);
}
} // namespace dialogs

} // namespace kp
