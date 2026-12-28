#include "ThemeManager.h"
#include "Controller.h"
#include "KeptFile.h"

#include <algorithm>

namespace kp
{
using namespace juce;
using theme::Making;

static String dots (const char* w) { return String (w) + String::fromUTF8 ("\xe2\x80\xa6"); }

//==============================================================================
namespace themefiles
{
static const char* const ending = ".kalibretheme";
static File& where() { static File f; return f; }

void useFolder (const File& f) { where() = f; }
File folder() { return where(); }
static File fileFor (const String& name) { return folder().getChildFile (File::createLegalFileName (name) + ending); }
static String hex (Colour c) { return "#" + c.toDisplayString (false).toUpperCase(); }

static std::optional<Colour> colour (const String& typed)
{
    auto t = typed.trim().trimCharactersAtStart ("#");
    if (! t.containsOnly ("0123456789abcdefABCDEF")) return std::nullopt;
    if (t.length() == 3) t = String::charToString (t[0]) + String::charToString (t[0]) + String::charToString (t[1])
                             + String::charToString (t[1]) + String::charToString (t[2]) + String::charToString (t[2]);
    if (t.length() != 6) return std::nullopt;
    return Colour (0xff000000u | (uint32) t.getHexValue32());
}

String text (const Making& m)
{
    String s;
    s << "Kalibre theme 1\nname " << m.name << "\n";
    for (int i = 0; i < Making::count; ++i) s << Making::said (i).key << " " << hex (m.colours[(size_t) i]) << "\n";
    return s;
}

std::optional<Making> read (const String& words)
{
    const auto lines = StringArray::fromLines (words);
    if (lines.isEmpty() || ! lines[0].startsWith ("Kalibre theme")) return std::nullopt;
    Making m = theme::makingOf (theme::palettes().front());   // a colour a later version adds, or one that's missing: the first theme's
    m.name = {};
    for (auto& l : lines)
    {
        const auto key = l.upToFirstOccurrenceOf (" ", false, false), rest = l.fromFirstOccurrenceOf (" ", false, false).trim();
        if (key == "name") m.name = rest;
        for (int i = 0; i < Making::count; ++i)
            if (key == Making::said (i).key) if (const auto c = colour (rest)) m.colours[(size_t) i] = *c;
    }
    if (m.name.isEmpty()) return std::nullopt;
    return m;
}

static bool sameName (const String& a, const String& b)
{
    return a.equalsIgnoreCase (b) || File::createLegalFileName (a).equalsIgnoreCase (File::createLegalFileName (b));
}

static bool taken (const String& n, int among)
{
    for (int i = 0; i < among; ++i) if (sameName (String::fromUTF8 (theme::palettes()[(size_t) i].name), n)) return true;
    return false;
}

String freeName (const String& wanted)
{
    String base = wanted.trim();
    if (File::createLegalFileName (base).trim().isEmpty()) base = "My Theme";
    String n = base;
    for (int i = 2; taken (n, (int) theme::palettes().size()); ++i) n = base + " " + String (i);
    return n;
}

std::vector<Making> load()
{
    std::vector<Making> all;
    if (! folder().isDirectory()) return all;
    const auto twice = [&all] (const String& n)
    {
        return taken (n, theme::builtIn()) || std::any_of (all.begin(), all.end(), [&n] (const Making& o) { return sameName (o.name, n); });
    };
    auto files = folder().findChildFiles (File::findFiles, false, "*" + String (ending));
    files.sort();
    for (auto& f : files)
        if (auto m = f.getSize() < 65536 ? read (f.loadFileAsString()) : std::nullopt)
        {
            // One copied by hand, its name still another's: its file's.
            if (twice (m->name)) m->name = f.getFileNameWithoutExtension();
            if (! twice (m->name)) all.push_back (*m);
        }
    std::sort (all.begin(), all.end(), [] (const Making& a, const Making& b) { return a.name.compareIgnoreCase (b.name) < 0; });
    return all;
}

bool save (const Making& m)
{
    return folder().createDirectory().wasOk() && replaceText (fileFor (m.name), text (m));
}

bool remove (const String& name)
{
    // Whichever file says it's this one: its own, or one given another name by hand.
    if (const auto f = fileFor (name); f.existsAsFile())
        if (const auto m = read (f.loadFileAsString()); m && m->name == name) return f.deleteFile();
    for (auto& f : folder().findChildFiles (File::findFiles, false, "*" + String (ending)))
        if (const auto m = read (f.loadFileAsString()); m && (m->name == name || f.getFileNameWithoutExtension() == name)) return f.deleteFile();
    return false;
}
} // namespace themefiles

//==============================================================================
static String nameOf (int place) { return String::fromUTF8 (theme::palettes()[(size_t) place].name); }

static void keep (Settings& s, int place)
{
    s.set ("themeName", nameOf (place));
    s.set ("theme", place < 11 ? place : 0);   // for a player before 0.5.0, which had the first eleven
}

void useKeptTheme (Settings& s)
{
    themefiles::useFolder (s.file ("Themes"));
    theme::setOwnThemes (themefiles::load());
    theme::usePalette (theme::paletteKept (s.get ("themeName"), s.getInt ("theme", 0)));
}

void chooseTheme (Context& ctx, int place, bool say)
{
    theme::usePalette (place);
    keep (ctx.c.settings, theme::currentPalette());
    if (ctx.themeChanged) ctx.themeChanged();
    if (say) ctx.c.say ("Theme: " + nameOf (theme::currentPalette()) + ".");
}

//==============================================================================
namespace
{
constexpr int ringed = 3;

// The player's window, small, in a theme's own colours.
void drawSmallWindow (Graphics& g, Rectangle<float> r, const theme::Palette& p)
{
    const float u = r.getHeight() / 100.0f;   // a hundredth of its height
    const float corner = 4.0f;
    Graphics::ScopedSaveState keptClip (g);
    Path outline;
    outline.addRoundedRectangle (r, corner);
    g.reduceClipRegion (outline);
    g.fillAll (p.ground);
    const auto part = [&] (float x, float y, float w, float h, Colour c, float round = 0.0f)
    {
        g.setColour (c);
        g.fillRoundedRectangle (r.getX() + x * r.getWidth(), r.getY() + y * u, w * r.getWidth(), h * u, round * u);
    };
    // The message line, and the playlists' tabs: one chosen.
    part (0.0f, 0, 1.0f, 11, p.raised);
    part (0.04f, 4, 0.30f, 4, p.text, 2);
    part (0.36f, 14, 0.16f, 9, p.accent, 3);
    part (0.54f, 14, 0.16f, 9, p.control, 3);
    // The library on the left, one row of it chosen.
    part (0.0f, 14, 0.32f, 64, p.roll);
    part (0.0f, 32, 0.32f, 10, p.rule);
    for (int i = 0; i < 6; ++i)
    {
        part (0.03f, 24.0f + 10.0f * (float) i, i % 2 ? 0.17f : 0.13f, 4, p.text, 2);
        part (0.26f, 24.0f + 10.0f * (float) i, 0.03f, 4, p.textSecondary, 2);
    }
    // The playlist: every other row, the track that's playing.
    part (0.335f, 25, 0.665f, 53, p.roll);
    for (int i = 0; i < 5; ++i)
    {
        const float y = 26.0f + 10.4f * (float) i;
        if (i % 2) part (0.335f, y, 0.665f, 10.4f, p.lane);
        if (i == 1) part (0.335f, y, 0.012f, 10.4f, p.accent);
        static constexpr float wide[] { 0.22f, 0.28f, 0.18f, 0.25f, 0.21f };
        part (0.37f, y + 3, wide[i], 4, p.text, 2);
        part (0.72f, y + 3, 0.12f, 4, p.textSecondary, 2);
        part (0.90f, y + 3, 0.06f, 4, p.textSecondary, 2);
    }
    part (0.32f, 14, 0.008f, 64, p.rule);
    // The transport: buttons, where the track is, a meter.
    part (0.0f, 80, 1.0f, 20, p.raised);
    part (0.0f, 79, 1.0f, 1.2f, p.rule);
    for (int i = 0; i < 3; ++i) part (0.04f + 0.085f * (float) i, 85, 0.07f, 10, i == 1 ? p.accent : p.control, 3);
    part (0.32f, 88, 0.42f, 4, p.lane, 2);
    part (0.32f, 88, 0.19f, 4, p.control, 2);
    part (0.505f, 85, 0.01f, 10, p.playhead);
    part (0.79f, 86, 0.17f, 3.4f, p.sunken);
    part (0.79f, 91, 0.17f, 3.4f, p.sunken);
    for (float y : { 86.0f, 91.0f }) { part (0.79f, y, 0.10f, 3.4f, p.meterGreen); part (0.89f, y, 0.025f, 3.4f, p.meterAmber); }
    part (0.945f, 86, 0.015f, 3.4f, p.warn);
    g.setColour (p.edge);
    g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
}

// What a screen reader is told of a card or a row: one of several, chosen or not, and pressed to choose it.
std::unique_ptr<AccessibilityHandler> oneOfSeveral (Component& c, std::function<bool()> on, std::function<void()> press)
{
    struct Handler : AccessibilityHandler
    {
        Handler (Component& x, AccessibilityActions a, std::function<bool()> o) : AccessibilityHandler (x, AccessibilityRole::radioButton, std::move (a)), isOn (std::move (o)) {}
        AccessibleState getCurrentState() const override
        {
            const auto s = AccessibilityHandler::getCurrentState().withCheckable();
            return isOn() ? s.withChecked() : s;
        }
        std::function<bool()> isOn;
    };
    auto actions = AccessibilityActions().addAction (AccessibilityActionType::press, press).addAction (AccessibilityActionType::toggle, press);
    return std::make_unique<Handler> (c, std::move (actions), std::move (on));
}

bool plain (const KeyPress& k, int code) { return k.getKeyCode() == code && ! k.getModifiers().isAnyModifierKeyDown(); }
bool pressed (const KeyPress& k) { return plain (k, KeyPress::spaceKey) || plain (k, KeyPress::returnKey); }
} // namespace

//==============================================================================
// One theme: its picture and its name. A click or Space uses it.
class ThemeManagerView::Card : public Component
{
public:
    Card (ThemeManagerView& v, int p) : owner (v), place (p)
    {
        setTitle (nameOf (p));
        setDescription ("Uses this theme.");
        setWantsKeyboardFocus (true);
        setRepaintsOnMouseActivity (true);
    }
    void paint (Graphics& g) override
    {
        if (place >= (int) theme::palettes().size()) return;
        const bool on = theme::currentPalette() == place;
        const int names = theme::px (22);
        const auto picture = getLocalBounds().withTrimmedBottom (names).reduced (ringed + 1).toFloat();
        if (on || isMouseOver())
        {
            g.setColour (on ? theme::accent : theme::edge);
            g.fillRoundedRectangle (picture.expanded (on ? (float) ringed : 1.5f), 4.0f + (float) ringed);
        }
        drawSmallWindow (g, picture, theme::palettes()[(size_t) place]);
        // The chosen one's told by a tick too, not by colour alone.
        g.setColour (theme::text);
        g.setFont (theme::font (theme::bodyPoints, on));
        g.drawText ((on ? String::fromUTF8 ("\xe2\x9c\x93 ") : String()) + nameOf (place), getLocalBounds().removeFromBottom (names).reduced (2, 0), Justification::centred, true);
        if (hasKeyboardFocus (false) && byKeyboard) theme::drawFocusRing (g, getLocalBounds().toFloat());
    }
    void mouseDown (const MouseEvent&) override { chooseTheme (owner.ctx, place, true); }
    void mouseDoubleClick (const MouseEvent&) override { if (place >= theme::builtIn()) owner.edit(); }
    void focusGained (FocusChangeType how) override { byKeyboard = how != focusChangedByMouseClick; repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }
    bool keyPressed (const KeyPress&) override;
    std::unique_ptr<AccessibilityHandler> createAccessibilityHandler() override
    {
        return oneOfSeveral (*this, [this] { return theme::currentPalette() == place; }, [this] { chooseTheme (owner.ctx, place, true); });
    }

private:
    ThemeManagerView& owner;
    const int place;
    bool byKeyboard = false;
};

// Every card, the user's then the player's, as many across as there's room for.
class ThemeManagerView::Grid : public Component
{
public:
    explicit Grid (ThemeManagerView& v) : owner (v) { setTitle ("Themes"); }
    // As many cards as there are themes, laid out so wide; how high that comes to.
    int lay (int width)
    {
        const int n = (int) theme::palettes().size();
        StringArray now;
        for (int i = 0; i < n; ++i) now.add (nameOf (i));
        if (now != names)
        {
            names = now;
            cards.clear();
            for (int i = 0; i < n; ++i) { cards.push_back (std::make_unique<Card> (owner, i)); addAndMakeVisible (*cards.back()); }
        }
        across = jmax (1, width / theme::px (172));
        const int w = width / across, h = theme::px (128);
        int y = 0;
        heads.clear();
        const auto group = [&] (const char* called, int from, int to)
        {
            heads.push_back ({ y, called });
            y += theme::px (28);
            for (int i = from; i < to; ++i) cards[(size_t) i]->setBounds (Rectangle<int> (((i - from) % across) * w, y + ((i - from) / across) * h, w, h).reduced (theme::px (4)));
            y += ((to - from + across - 1) / across) * h;
        };
        // The user's own first: they're why the list's longer.
        if (n > theme::builtIn()) group ("Your Themes", theme::builtIn(), n);
        group ("Kalibre's Themes", 0, theme::builtIn());
        return y;
    }
    void paint (Graphics& g) override
    {
        g.setColour (theme::text);
        g.setFont (theme::font (theme::bodyPoints, true));
        for (auto& [y, words] : heads) g.drawText (words, theme::px (6), y, getWidth() - theme::px (12), theme::px (26), Justification::centredLeft, true);
    }
    // An arrow key's: the card that way in the same group, or none.
    void go (int from, int dx, int dy)
    {
        const bool own = from >= theme::builtIn();
        const int to = from + dx + dy * across, first = own ? theme::builtIn() : 0, last = own ? (int) cards.size() : theme::builtIn();
        if (to < first || to >= last) return;
        chooseTheme (owner.ctx, to, true);
        cards[(size_t) to]->grabKeyboardFocus();
        see (to);
    }
    void see (int card)
    {
        if (card < 0 || card >= (int) cards.size()) return;
        const auto b = cards[(size_t) card]->getBounds(), seen = owner.scroll.getViewArea();
        if (b.getY() < seen.getY()) owner.scroll.setViewPosition (0, jmax (0, b.getY() - theme::px (30)));
        else if (b.getBottom() > seen.getBottom()) owner.scroll.setViewPosition (0, b.getBottom() - seen.getHeight() + theme::px (4));
    }

private:
    ThemeManagerView& owner;
    std::vector<std::unique_ptr<Card>> cards;
    std::vector<std::pair<int, const char*>> heads;
    StringArray names;
    int across = 1;
};

bool ThemeManagerView::Card::keyPressed (const KeyPress& k)
{
    if (plain (k, KeyPress::leftKey))  { owner.grid->go (place, -1, 0); return true; }
    if (plain (k, KeyPress::rightKey)) { owner.grid->go (place, 1, 0); return true; }
    if (plain (k, KeyPress::upKey))    { owner.grid->go (place, 0, -1); return true; }
    if (plain (k, KeyPress::downKey))  { owner.grid->go (place, 0, 1); return true; }
    if (pressed (k)) { chooseTheme (owner.ctx, place, true); return true; }
    return false;
}

//==============================================================================
// The Creator's list: each part of the player, its colour beside it; the one the picker's changing is lit.
class ThemeManagerView::Roles : public Component
{
public:
    explicit Roles (ThemeManagerView& v)
    {
        setTitle ("Colours");
        for (int i = 0; i < Making::count; ++i)
            if (Making::shown (i)) { rows.push_back (std::make_unique<Row> (v, i, (int) rows.size())); addAndMakeVisible (*rows.back()); }
    }
    void resized() override
    {
        const int n = (int) rows.size();
        for (int i = 0; i < n; ++i)
        {
            const int top = getHeight() * i / n, foot = getHeight() * (i + 1) / n;
            rows[(size_t) i]->setBounds (0, top, getWidth(), foot - top);
        }
    }

private:
    struct Row : Component, SettableTooltipClient
    {
        Row (ThemeManagerView& v, int r, int n) : owner (v), role (r), at (n)
        {
            setTitle (Making::said (r).name);
            setDescription (Making::said (r).tip);
            setTooltip (theme::wrapTip (Making::said (r).tip));
            setWantsKeyboardFocus (true);
            setRepaintsOnMouseActivity (true);
        }
        void paint (Graphics& g) override
        {
            if (! owner.draft) return;
            const bool on = owner.role == role;
            if (on || isMouseOver())
            {
                g.setColour (on ? theme::rule : theme::frameHover);
                g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 4.0f);
            }
            const float s = (float) jmin (getHeight() - 8, theme::px (18));
            const Rectangle<float> swatch (10.0f, ((float) getHeight() - s) * 0.5f, s * 1.7f, s);
            g.setColour (owner.draft->colours[(size_t) role]);
            g.fillRoundedRectangle (swatch, 4.0f);
            g.setColour (theme::edge);
            g.drawRoundedRectangle (swatch.reduced (0.5f), 4.0f, 1.0f);
            g.setColour (theme::text);
            g.setFont (theme::font (theme::bodyPoints, on));
            g.drawText (Making::said (role).name, getLocalBounds().withTrimmedLeft ((int) swatch.getRight() + 10).withTrimmedRight (6), Justification::centredLeft, true);
            if (hasKeyboardFocus (false) && byKeyboard) theme::drawFocusRing (g, getLocalBounds().toFloat());
        }
        void mouseDown (const MouseEvent&) override { owner.choose (role); }
        void focusGained (FocusChangeType how) override { byKeyboard = how != focusChangedByMouseClick; repaint(); }
        void focusLost (FocusChangeType) override { repaint(); }
        bool keyPressed (const KeyPress& k) override
        {
            if (pressed (k)) { owner.choose (role); return true; }
            const bool up = plain (k, KeyPress::upKey);
            if (! up && ! plain (k, KeyPress::downKey)) return false;
            auto& all = owner.roles->rows;
            const int to = at + (up ? -1 : 1);
            if (to >= 0 && to < (int) all.size()) { owner.choose (all[(size_t) to]->role); all[(size_t) to]->grabKeyboardFocus(); }
            return true;
        }
        std::unique_ptr<AccessibilityHandler> createAccessibilityHandler() override
        {
            return oneOfSeveral (*this, [this] { return owner.role == role; }, [this] { owner.choose (role); });
        }
        ThemeManagerView& owner;
        const int role, at;
        bool byKeyboard = false;
    };
    std::vector<std::unique_ptr<Row>> rows;
};

// The picker: how strong across and how bright up, and the hue along a strip below.
class ThemeManagerView::Picker : public Component
{
public:
    explicit Picker (ThemeManagerView& v) : owner (v)
    {
        setTitle ("Colour Picker");
        setDescription ("Drag for the shade; drag the strip below for the hue. The arrow keys move the shade, with Shift the hue.");
        setWantsKeyboardFocus (true);
    }
    // The colour from elsewhere: a grey keeps the hue that was there, or it would jump to red.
    void take (Colour c)
    {
        if (c != now())
        {
            float h, s, b;
            c.getHSB (h, s, b);
            if (s > 0.001f && b > 0.001f) hue = h;
            if (b > 0.001f) strong = s;
            bright = b;
        }
        repaint();
    }
    Colour now() const { return Colour::fromHSV (hue, strong, bright, 1.0f); }
    Rectangle<float> square() const { return getLocalBounds().toFloat().reduced (9).withTrimmedBottom ((float) theme::px (30)); }
    Rectangle<float> strip() const { return getLocalBounds().toFloat().reduced (9).removeFromBottom ((float) theme::px (18)); }
    void paint (Graphics& g) override
    {
        const auto a = square(), b = strip();
        if (a.getWidth() < 4 || a.getHeight() < 4) return;
        if (! shades.isValid() || shadesHue != hue)
        {
            shades = Image (Image::RGB, 64, 64, false);
            shadesHue = hue;
            Image::BitmapData to (shades, Image::BitmapData::writeOnly);
            for (int y = 0; y < 64; ++y) for (int x = 0; x < 64; ++x) to.setPixelColour (x, y, Colour::fromHSV (hue, (float) x / 63.0f, 1.0f - (float) y / 63.0f, 1.0f));
        }
        if (! hues.isValid())
        {
            hues = Image (Image::RGB, 360, 4, false);
            Image::BitmapData to (hues, Image::BitmapData::writeOnly);
            for (int y = 0; y < 4; ++y) for (int x = 0; x < 360; ++x) to.setPixelColour (x, y, Colour::fromHSV ((float) x / 360.0f, 1.0f, 1.0f, 1.0f));
        }
        g.drawImage (shades, a);
        g.drawImage (hues, b);
        g.setColour (theme::edge);
        g.drawRect (a, 1.0f);
        g.drawRect (b, 1.0f);
        const auto ring = [&g] (float x, float y, float r, Colour inside)
        {
            const auto at = Rectangle<float> (2 * r, 2 * r).withCentre ({ x, y });
            g.setColour (inside);
            g.fillEllipse (at);
            g.setColour (Colours::black);
            g.drawEllipse (at, 3.5f);
            g.setColour (Colours::white);
            g.drawEllipse (at, 1.6f);
        };
        ring (a.getX() + strong * a.getWidth(), a.getY() + (1.0f - bright) * a.getHeight(), 7.0f, now());
        ring (b.getX() + hue * b.getWidth(), b.getCentreY(), b.getHeight() * 0.5f, Colour::fromHSV (hue, 1.0f, 1.0f, 1.0f));
        if (hasKeyboardFocus (false) && byKeyboard) theme::drawFocusRing (g, getLocalBounds().toFloat());
    }
    void mouseDown (const MouseEvent& e) override { onStrip = e.position.y > square().getBottom() + 4; moved (e.position); }
    void mouseDrag (const MouseEvent& e) override { moved (e.position); }
    void mouseUp (const MouseEvent&) override { owner.setColour (now(), true); }
    void focusGained (FocusChangeType how) override { byKeyboard = how != focusChangedByMouseClick; repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }
    bool keyPressed (const KeyPress& k) override
    {
        const int code = k.getKeyCode();
        const int dx = code == KeyPress::leftKey ? -1 : code == KeyPress::rightKey ? 1 : 0, dy = code == KeyPress::downKey ? -1 : code == KeyPress::upKey ? 1 : 0;
        if (dx == 0 && dy == 0) return false;
        if (k.getModifiers().isShiftDown()) hue = jlimit (0.0f, 0.999f, hue + 0.01f * (float) (dx + dy));
        else { strong = jlimit (0.0f, 1.0f, strong + 0.02f * (float) dx); bright = jlimit (0.0f, 1.0f, bright + 0.02f * (float) dy); }
        owner.setColour (now(), true);
        repaint();
        return true;
    }

private:
    void moved (Point<float> m)
    {
        const auto a = square(), b = strip();
        if (onStrip) hue = jlimit (0.0f, 0.999f, (m.x - b.getX()) / b.getWidth());
        else
        {
            strong = jlimit (0.0f, 1.0f, (m.x - a.getX()) / a.getWidth());
            bright = jlimit (0.0f, 1.0f, 1.0f - (m.y - a.getY()) / a.getHeight());
        }
        owner.setColour (now(), false);
        repaint();
    }
    ThemeManagerView& owner;
    float hue = 0, strong = 0, bright = 0, shadesHue = -1;
    bool onStrip = false, byKeyboard = false;
    Image shades, hues;
};

// What it'll look like, as it's dragged; all of the player follows when it's let go.
class ThemeManagerView::Preview : public Component
{
public:
    explicit Preview (ThemeManagerView& v) : owner (v) { setTitle ("Preview"); setInterceptsMouseClicks (false, false); }
    void paint (Graphics& g) override { if (owner.draft) drawSmallWindow (g, getLocalBounds().toFloat(), theme::made (*owner.draft)); }

private:
    ThemeManagerView& owner;
};

//==============================================================================
ThemeManagerView::ThemeManagerView (Context& x)
    : ctx (x), grid (std::make_unique<Grid> (*this)), roles (std::make_unique<Roles> (*this)),
      picker (std::make_unique<Picker> (*this)), preview (std::make_unique<Preview> (*this)),
      newButton (dots ("New Theme"), "Make a theme of your own, from the one in use."),
      editButton (dots ("Edit"), "Change this theme's colours or its name. Kalibre's own can't be changed."),
      deleteButton (dots ("Delete"), "Delete this theme. Kalibre's own can't be deleted."),
      cancelButton ("Cancel", "Leave the theme as it was."), saveButton ("Save", "Keep this theme.")
{
    setTitle ("Theme Manager");
    scroll.setViewedComponent (grid.get(), false);
    scroll.setScrollBarsShown (true, false);
    for (Component* v : std::initializer_list<Component*> { &scroll, roles.get(), picker.get(), preview.get(), &newButton, &editButton, &deleteButton, &cancelButton,
                                                            &saveButton, &hint, &nameLabel, &roleName, &roleTip, &codeLabel, &previewLabel, &note, &name, &code })
        addChildComponent (v);
    newButton.onClick = [this] { newTheme(); };
    editButton.onClick = [this] { edit(); };
    deleteButton.onClick = [this] { askToDelete(); };
    cancelButton.onClick = [this] { cancel(); };
    saveButton.onClick = [this] { save(); };
    nameLabel.setText ("Name", dontSendNotification);
    codeLabel.setText ("Code", dontSendNotification);
    previewLabel.setText ("Preview", dontSendNotification);
    note.setText ("Shades move a little where words would be hard to read.", dontSendNotification);
    for (auto* l : { &hint, &nameLabel, &roleName, &roleTip, &codeLabel, &previewLabel, &note }) { l->setBorderSize ({}); l->setMinimumHorizontalScale (1.0f); }
    roleTip.setJustificationType (Justification::topLeft);
    note.setJustificationType (Justification::topLeft);
    name.setTitle ("Theme Name");
    name.setTooltip ("What the theme's called.");
    name.setInputRestrictions (40);
    name.setSelectAllWhenFocused (true);
    name.onTextChange = [this] { if (draft && name.getText().trim().isNotEmpty()) draft->name = name.getText().trim(); };
    code.setTitle ("Colour Code");
    code.setTooltip ("The colour as a code, #RRGGBB.");
    code.setInputRestrictions (7, "#0123456789abcdefABCDEF");
    code.setSelectAllWhenFocused (true);
    code.onReturnKey = code.onFocusLost = [this]
    {
        if (! draft) return;
        if (const auto c = themefiles::colour (code.getText()); c && *c != draft->colours[(size_t) role]) setColour (*c, true);
        else code.setText (themefiles::hex (draft->colours[(size_t) role]), false);
    };
    for (auto* e : { &name, &code }) e->onEscapeKey = [this] { closing ([] {}); };
    setWantsKeyboardFocus (true);
    refresh();
}

ThemeManagerView::~ThemeManagerView()
{
    code.onFocusLost = nullptr;
    if (changed()) save();
    else cancel();
}

void ThemeManagerView::paint (Graphics& g) { g.fillAll (theme::ground); }
void ThemeManagerView::resized() { refresh(); }
void ThemeManagerView::lookAndFeelChanged() { if (grid) refresh(); }

void ThemeManagerView::refresh()
{
    const bool own = theme::currentPalette() >= theme::builtIn();
    for (Component* v : std::initializer_list<Component*> { &scroll, &newButton, &editButton, &deleteButton, &hint }) v->setVisible (! draft);
    for (Component* v : std::initializer_list<Component*> { roles.get(), picker.get(), preview.get(), &cancelButton, &saveButton, &nameLabel, &roleName, &roleTip,
                                                            &codeLabel, &previewLabel, &note, &name, &code }) v->setVisible (draft.has_value());
    editButton.setEnabled (own);
    deleteButton.setEnabled (own);
    newButton.setEnabled ((int) theme::ownThemes().size() < theme::mostOwn);
    saveButton.setToggleState (true, dontSendNotification);   // the main one
    hint.setText (own ? "Double-click one of your themes to change it." : "New Theme begins with the colours of the theme in use.", dontSendNotification);

    for (auto* l : { &hint, &roleTip, &note, &codeLabel }) { l->setFont (theme::font (l == &roleTip ? theme::bodyPoints : theme::smallPoints)); l->setColour (Label::textColourId, theme::textSecondary); }
    for (auto* l : { &nameLabel, &roleName, &previewLabel }) { l->setFont (theme::font (theme::bodyPoints, true)); l->setColour (Label::textColourId, theme::text); }
    for (auto* e : { &name, &code })
    {
        e->setColour (TextEditor::textColourId, theme::text);
        e->setColour (TextEditor::highlightedTextColourId, theme::text);
        e->setColour (TextEditor::highlightColourId, theme::rule);
        e->applyFontToAllText (theme::font());
        e->applyColourToAllText (theme::text);
        e->setIndents (theme::px (6), jmax (0, (theme::px (28) - (int) std::ceil (theme::font().getHeight())) / 2));
    }

    auto r = getLocalBounds().reduced (theme::px (16));
    const int high = theme::px (28), between = theme::px (8);
    auto foot = r.removeFromBottom (high);
    r.removeFromBottom (theme::px (12));
    const auto wide = [] (theme::HouseButton& b) { return b.idealWidth(); };
    if (! draft)
    {
        for (auto* b : { &newButton, &editButton, &deleteButton }) { b->setBounds (foot.removeFromLeft (wide (*b))); foot.removeFromLeft (between); }
        hint.setBounds (foot.withTrimmedLeft (theme::px (4)));
        scroll.setBounds (r);
        const int w = r.getWidth() - scroll.getScrollBarThickness();
        if (w > 0) grid->setSize (w, grid->lay (w));
    }
    else
    {
        saveButton.setBounds (foot.removeFromRight (wide (saveButton)));
        foot.removeFromRight (between);
        cancelButton.setBounds (foot.removeFromRight (wide (cancelButton)));
        auto top = r.removeFromTop (high);
        r.removeFromTop (theme::px (12));
        nameLabel.setBounds (top.removeFromLeft (theme::px (52)));
        name.setBounds (top.removeFromLeft (theme::px (300)));
        roles->setBounds (r.removeFromLeft (theme::px (190)));
        r.removeFromLeft (theme::px (16));
        auto right = r.removeFromRight (jmin (theme::px (290), r.getWidth() / 2));
        r.removeFromRight (theme::px (16));
        previewLabel.setBounds (right.removeFromTop (theme::px (20)));
        preview->setBounds (right.removeFromTop (theme::px (190)));
        right.removeFromTop (between);
        note.setBounds (right.removeFromTop (theme::px (36)));
        roleName.setText (Making::said (role).name, dontSendNotification);
        roleTip.setText (Making::said (role).tip, dontSendNotification);
        roleName.setBounds (r.removeFromTop (theme::px (20)));
        roleTip.setBounds (r.removeFromTop (theme::px (54)));
        auto codes = r.removeFromBottom (high);
        r.removeFromBottom (theme::px (6));
        codeLabel.setBounds (codes.removeFromLeft (theme::px (44)));
        code.setBounds (codes.removeFromLeft (theme::px (100)));
        if (! code.hasKeyboardFocus (true)) code.setText (themefiles::hex (draft->colours[(size_t) role]), false);
        picker->setBounds (r);
    }
    repaint();
}

void ThemeManagerView::use (int p)
{
    theme::usePalette (p);
    if (ctx.themeChanged) ctx.themeChanged();
    refresh();
}

int ThemeManagerView::place (const String& n) const
{
    for (int i = theme::builtIn(); i < (int) theme::palettes().size(); ++i) if (n == nameOf (i)) return i;
    return -1;
}

void ThemeManagerView::newTheme()
{
    if (draft || (int) theme::ownThemes().size() >= theme::mostOwn) return;
    auto m = theme::makingOf (theme::palettes()[(size_t) theme::currentPalette()]);
    m.name = themefiles::freeName ("My Theme");
    begin (std::move (m), {});
}

void ThemeManagerView::edit()
{
    const int at = theme::currentPalette() - theme::builtIn();
    if (draft || at < 0 || at >= (int) theme::ownThemes().size()) return;
    const auto m = theme::ownThemes()[(size_t) at];
    begin (m, m.name);
}

void ThemeManagerView::begin (Making m, const String& savedAs)
{
    before = theme::currentPalette();
    editing = savedAs;
    draft = opened = std::move (m);
    role = 0;
    shownAt = savedAs.isEmpty() ? -1 : before - theme::builtIn();
    name.setText (draft->name, false);
    picker->take (draft->colours[0]);
    show();
}

// The draft among the user's (in its own place, or at the end), and used: all of the player in it.
void ThemeManagerView::show()
{
    if (! draft) return;
    auto all = theme::ownThemes();
    if (shownAt >= 0 && shownAt < (int) all.size()) all[(size_t) shownAt] = *draft;
    else { shownAt = (int) all.size(); all.push_back (*draft); }
    theme::setOwnThemes (std::move (all));
    use (theme::builtIn() + shownAt);
}

void ThemeManagerView::choose (int r)
{
    if (! draft) return;
    role = jlimit (0, (int) Making::count - 1, r);
    picker->take (draft->colours[(size_t) role]);
    refresh();
}

void ThemeManagerView::setColour (Colour c, bool settled)
{
    if (! draft) return;
    draft->colours[(size_t) role] = c.withAlpha (1.0f);
    picker->take (c.withAlpha (1.0f));
    code.setText (themefiles::hex (c), false);
    if (settled) show();
    else { preview->repaint(); roles->repaint(); }
}

bool ThemeManagerView::save()
{
    if (! draft) return true;
    // Its own name, or the next one free; what it was called before isn't in its way.
    const auto were = theme::ownThemes();
    auto all = were;
    if (shownAt >= 0 && shownAt < (int) all.size()) all.erase (all.begin() + shownAt);
    auto m = *draft;
    theme::setOwnThemes (all);
    m.name = themefiles::freeName (m.name);
    if (! themefiles::save (m))
    {
        theme::setOwnThemes (were);
        use (theme::builtIn() + shownAt);
        ctx.c.say ("Theme not saved: the Themes folder can't be written to.", true);
        return false;
    }
    if (editing.isNotEmpty() && editing != m.name) themefiles::remove (editing);
    all.push_back (m);
    std::sort (all.begin(), all.end(), [] (const Making& a, const Making& b) { return a.name.compareIgnoreCase (b.name) < 0; });
    theme::setOwnThemes (std::move (all));
    draft.reset();
    shownAt = -1;
    chooseTheme (ctx, place (m.name), false);
    refresh();
    grid->see (place (m.name));
    ctx.c.say ("Theme saved: " + m.name + ".");
    return true;
}

void ThemeManagerView::cancel()
{
    if (! draft) return;
    auto all = theme::ownThemes();
    if (shownAt >= 0 && shownAt < (int) all.size())
    {
        if (editing.isNotEmpty()) all[(size_t) shownAt] = opened;
        else all.erase (all.begin() + shownAt);
    }
    theme::setOwnThemes (std::move (all));
    draft.reset();
    shownAt = -1;
    use (before);
}

void ThemeManagerView::closing (std::function<void()> then)
{
    if (! changed()) { cancel(); then(); return; }
    const auto o = MessageBoxOptions().withIconType (MessageBoxIconType::NoIcon).withTitle ("Save theme?").withMessage ("Unsaved changes will be lost.")
                       .withButton ("Save", 1).withButton ("Don't Save", 2).withButton ("Cancel", 0).withAssociatedComponent (this);
    AlertWindow::showAsync (o, [safe = SafePointer<ThemeManagerView> (this), then] (int r)
    {
        if (safe == nullptr || r == 0) return;
        if (r == 1 && ! safe->save()) return;
        safe->cancel();
        then();
    });
}

void ThemeManagerView::askToDelete()
{
    if (draft || theme::currentPalette() < theme::builtIn()) return;
    const auto o = MessageBoxOptions().withIconType (MessageBoxIconType::NoIcon).withTitle ("Delete theme \"" + nameOf (theme::currentPalette()) + "\"?")
                       .withMessage ("It can't be brought back.").withButton ("Delete", 1).withButton ("Cancel", 0).withAssociatedComponent (this);
    AlertWindow::showAsync (o, [safe = SafePointer<ThemeManagerView> (this)] (int r) { if (r == 1 && safe != nullptr) safe->deleteTheme(); });
}

void ThemeManagerView::deleteTheme()
{
    const int at = theme::currentPalette() - theme::builtIn();
    auto all = theme::ownThemes();
    if (draft || at < 0 || at >= (int) all.size()) return;
    const auto called = all[(size_t) at].name;
    if (! themefiles::remove (called)) { ctx.c.say ("Theme not deleted: its file can't be removed.", true); return; }
    all.erase (all.begin() + at);
    chooseTheme (ctx, 0, false);
    theme::setOwnThemes (std::move (all));
    refresh();
    ctx.c.say ("Theme deleted: " + called + ".");
}

bool ThemeManagerView::keyPressed (const KeyPress& k)
{
    if (draft && plain (k, KeyPress::escapeKey)) { closing ([] {}); return true; }
    return false;
}

//==============================================================================
void dialogs::themeManager (Context& ctx)
{
    static Component::SafePointer<ThemeManagerView> shown;
    if (shown)
        if (auto* w = shown->findParentComponentOfClass<DocumentWindow>(); w && w->isVisible())   // not one just closed, about to go
        {
            w->toFront (true);
            return;
        }
    auto view = std::make_unique<ThemeManagerView> (ctx);
    shown = view.get();
    open ("Theme Manager", std::move (view), 920, 640, true, 760, 480);
}

} // namespace kp
