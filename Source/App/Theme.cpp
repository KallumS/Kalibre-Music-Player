#include "Theme.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <set>

namespace kp::theme
{
using namespace juce;

namespace
{
float textScale = 1.0f;
}

float scale() { return textScale; }

//==============================================================================
// Themes (decision 0132).
namespace
{
int paletteNow = 0;

// A colour moved lighter or darker, its hue kept, until it reads at `ratio` on `bg`.
Colour reach (Colour fg, Colour bg, double ratio)
{
    bool up = luminance (fg) >= luminance (bg);
    if (contrast (up ? Colour (0xffffffffu) : Colour (0xff000000u), bg) < ratio) up = ! up;   // a mid grey: there's room one way only (0032)
    float h = fg.getHue(), s = fg.getSaturation(), l = fg.getLightness();
    for (int i = 0; i < 200 && contrast (fg, bg) < ratio; ++i)
    {
        l = jlimit (0.0f, 1.0f, l + (up ? 0.01f : -0.01f));
        fg = Colour::fromHSL (h, s, l, 1.0f);
    }
    return fg;
}

struct Spec
{
    const char* name;
    float hue, saturation;          // the greys' lean, and how strongly
    Colour accent, warnText;
    bool light = false;
    float depth = 1.0f;             // how light a dark theme's grounds are (lower: darker)
    Colour control {};              // its buttons
};

// Every word moved until it reads, and what's pointed at or held, from the accent.
Palette readable (Palette p)
{
    p.accentHover = p.accent.interpolatedWith (Colour (0xffffffffu), 0.15f);   // toward white
    p.accentHeld = p.accent.darker (0.25f);
    // Every word 7:1 on what it sits on; things to see and grab 3:1 (0023's rule, every theme).
    for (auto bg : { p.ground, p.sunken, p.roll, p.raised, p.lane }) p.text = reach (p.text, bg, 7.2);
    for (auto bg : { p.ground, p.sunken, p.lane, p.roll }) p.textSecondary = reach (p.textSecondary, bg, 7.1);
    p.textOnRaised = reach (p.textOnRaised, p.raised, 7.1);
    p.warnText = reach (p.warnText, p.ground, 7.1);
    for (auto bg : { p.control, p.accent, p.accentHover, p.armAudio, p.armMidi }) p.ink = reach (p.ink, bg, 7.1);
    // Still short (a dark accent): the fill moves, not the ink.
    for (auto* fill : { &p.control, &p.accent, &p.accentHover, &p.armAudio, &p.armMidi }) *fill = reach (*fill, p.ink, 7.1);
    p.controlHeld = reach (p.controlHeld, p.ink, 4.6);
    p.edge = reach (p.edge, p.ground, 3.2);
    p.scrollGrab = reach (p.scrollGrab, p.sunken, 3.2);
    p.focusRing = p.playhead;
    return p;
}

Palette build (const Spec& t)
{
    Palette p {};
    p.name = t.name;
    p.light = t.light;
    auto grey = [&t] (float l, float satShare) { return Colour::fromHSL (t.hue, jlimit (0.0f, 1.0f, t.saturation * satShare), jlimit (0.0f, 1.0f, l), 1.0f); };
    const float accentHue = t.accent.getHue();
    if (! t.light)
    {
        const float d = t.depth;
        p.roll = grey (0.075f * d, 1.0f);   p.rowBlack = grey (0.085f * d, 1.0f);   p.rowWhite = grey (0.105f * d, 1.0f);
        p.sunken = grey (0.115f * d, 1.0f); p.lane = grey (0.135f * d, 1.0f);       p.frameHover = grey (0.15f * d, 1.0f);
        p.ground = grey (0.16f * d, 1.0f);  p.raised = grey (0.195f * d, 0.9f);     p.rule = grey (0.26f * d, 0.8f);
        p.scrollGrab = grey (0.47f, 0.5f);  p.edge = grey (0.58f, 0.4f);
        p.ink = grey (0.09f, 0.5f);
        p.textSecondary = grey (0.73f, 0.2f); p.textOnRaised = grey (0.78f, 0.2f);  p.text = grey (0.88f, 0.2f);
        p.playhead = grey (0.955f, 0.2f);
        p.rowInScale = Colour::fromHSL (accentHue, 0.25f, 0.15f * d + 0.02f, 1.0f);
        p.rowRoot = Colour::fromHSL (accentHue, 0.25f, 0.19f * d + 0.03f, 1.0f);
        p.warn = Colour (0xffD2483F);
        p.meterGreen = Colour (0xff7FD29A);
        p.meterAmber = Colour (0xffF2C46D);
        p.armAudio = Colour (0xffFF8577);
        p.armMidi = Colour (0xff7DB4E6);
    }
    else
    {
        p.roll = grey (0.985f, 1.0f);  p.rowWhite = grey (0.975f, 1.0f); p.rowBlack = grey (0.935f, 1.0f);
        p.sunken = grey (0.945f, 1.0f); p.lane = grey (0.925f, 1.0f);    p.frameHover = grey (0.915f, 1.0f);
        p.ground = grey (0.96f, 1.0f); p.raised = grey (0.995f, 0.5f);   p.rule = grey (0.80f, 0.8f);
        p.scrollGrab = grey (0.55f, 0.5f); p.edge = grey (0.50f, 0.4f);
        p.ink = grey (0.10f, 0.5f);
        p.textSecondary = grey (0.32f, 0.3f); p.textOnRaised = grey (0.32f, 0.3f); p.text = grey (0.12f, 0.3f);
        p.playhead = grey (0.18f, 0.3f);
        p.rowInScale = Colour::fromHSL (accentHue, 0.45f, 0.90f, 1.0f);
        p.rowRoot = Colour::fromHSL (accentHue, 0.45f, 0.85f, 1.0f);
        p.warn = Colour (0xffD2483F);
        p.meterGreen = Colour (0xff2E9E52);
        p.meterAmber = Colour (0xffC98A10);
        p.armAudio = Colour (0xffFF8577);
        p.armMidi = Colour (0xff7DB4E6);
    }
    p.control = t.control;
    p.controlHover = p.control.interpolatedWith (Colour (0xffffffffu), 0.35f);
    p.controlHeld = p.control.interpolatedWith (Colour (0xff000000u), 0.15f);
    p.accent = t.accent;
    p.warnText = t.warnText;
    return readable (p);
}

// A theme whose greys are chosen one by one, not made from a hue (0032).
struct Drawn
{
    const char* name;
    bool light;
    uint32 roll, sunken, lane, ground, raised, rule, edge, control, textSecondary, text, playhead, accent, warnText;
};

Palette build (const Drawn& d)
{
    const auto c = [] (uint32 rgb) { return Colour (0xff000000u | rgb); };
    const Colour white (0xffffffffu), black (0xff000000u);
    Palette p {};
    p.name = d.name;
    p.light = d.light;
    p.roll = c (d.roll); p.sunken = c (d.sunken); p.lane = c (d.lane); p.ground = c (d.ground); p.raised = c (d.raised);
    p.rule = c (d.rule); p.edge = c (d.edge); p.scrollGrab = p.edge;
    p.frameHover = p.lane.interpolatedWith (p.ground, 0.5f);
    p.rowWhite = d.light ? p.roll : p.roll.interpolatedWith (p.sunken, 0.8f);
    p.rowBlack = d.light ? p.roll.interpolatedWith (p.rule, 0.18f) : p.roll.interpolatedWith (p.sunken, 0.2f);
    p.control = c (d.control);
    p.controlHover = p.control.interpolatedWith (white, 0.35f);
    p.controlHeld = p.control.interpolatedWith (black, 0.15f);
    p.accent = c (d.accent);
    p.rowInScale = p.rowWhite.interpolatedWith (p.accent, d.light ? 0.13f : 0.10f);
    p.rowRoot = p.rowWhite.interpolatedWith (p.accent, d.light ? 0.24f : 0.17f);
    p.ink = p.ground.interpolatedWith (black, d.light ? 0.9f : 0.75f);
    p.text = c (d.text); p.textSecondary = p.textOnRaised = c (d.textSecondary);
    p.playhead = c (d.playhead);
    p.warn = Colour (0xffD2483F);
    p.meterGreen = d.light ? Colour (0xff2E9E52) : Colour (0xff7FD29A);
    p.meterAmber = d.light ? Colour (0xffC98A10) : Colour (0xffF2C46D);
    p.armAudio = Colour (0xffFF8577);
    p.armMidi = Colour (0xff7DB4E6);
    p.warnText = c (d.warnText);
    return readable (p);
}

// The first, as Kalibre has always looked: these very values.
Palette house()
{
    return { "Midnight Yellow", accent, control, ground, ink, controlHover, controlHeld, accentHover, accentHeld, armAudio, armMidi,
             roll, sunken, lane, frameHover, raised, rule, scrollGrab, edge, playhead,
             text, textSecondary, textOnRaised, warnText, focusRing, warn, meterGreen, meterAmber,
             rowWhite, rowBlack, rowInScale, rowRoot, false };
}
} // namespace

namespace
{
std::vector<Palette>& everyPalette()
{
    static std::vector<Palette> all = []
    {
        std::vector<Palette> v { house() };
        const Spec specs[] {
            { "Violet Lime",   0.760f, 0.46f, Colour (0xff9BFF5A), Colour (0xffFFB08F), false, 1.00f, Colour (0xffC9B0E8) },
            { "Crimson Night", 0.985f, 0.54f, Colour (0xffFF7E6E), Colour (0xffFFD27A), false, 1.00f, Colour (0xffE8B4B4) },
            { "Obsidian",      0.710f, 0.20f, Colour (0xffC9B6FF), Colour (0xffFF9E96), false, 0.40f, Colour (0xffA9A6BC) },
            { "Cobalt Flare",  0.625f, 0.62f, Colour (0xffFF8A70), Colour (0xffFFD86E), false, 1.15f, Colour (0xffA9BFF5) },
            { "Emerald Glow",  0.370f, 0.46f, Colour (0xff6CFF8E), Colour (0xffFFA796), false, 1.00f, Colour (0xffD8D9A4) },
            { "Ember Gold",    0.065f, 0.55f, Colour (0xffFFCB45), Colour (0xffFF9E96), false, 1.00f, Colour (0xffE3BE96) },
            { "Frostbite",     0.525f, 0.66f, Colour (0xff8FF3FF), Colour (0xffFFA99E), false, 0.85f, Colour (0xffD3E4EA) },
            { "Copper Tide",   0.455f, 0.56f, Colour (0xffFFA04D), Colour (0xffFFA9C9), false, 1.00f, Colour (0xff8FD0BC) },
            { "Plum Gold",     0.890f, 0.46f, Colour (0xffFFD166), Colour (0xffFFA99E), false, 1.15f, Colour (0xffF0B0D4) },
        };
        const Drawn drawn[] {
            //                             roll      sunken    lane      ground    raised    rule      edge      control   secondary text      playhead  accent    warning
            { "Pebble Lemon",       true,  0xD4CDB6, 0xD0C8AF, 0xCCC3A7, 0xC7BEA0, 0xDFDAC9, 0xA39462, 0x685E3D, 0xF0ECDD, 0x2E2A1E, 0x0D0C0A, 0x201E18, 0xFFE100, 0x8C1010 },
            { "Graphite Tangerine", false, 0x1E1C1A, 0x242220, 0x292624, 0x332F2C, 0x3E3A36, 0x4F4944, 0x9D958E, 0xC9C4BE, 0xC9C5C2, 0xE9E8E7, 0xF5F5F5, 0xFF7A00, 0xFFA9C9 },
            { "Gunmetal Blue",      false, 0x292C47, 0x2F3353, 0x35395C, 0x3D426B, 0x494F80, 0x5C63A0, 0x959AC2, 0xBFC6F0, 0xCACCDD, 0xE9EAEE, 0xF6F6F8, 0x78A0FF, 0xFFC08F },
            { "Slate Mint",         false, 0x273831, 0x2A3D36, 0x2F443D, 0x344B43, 0x3F5B50, 0x507467, 0x7EA597, 0xBFD9CC, 0xC7D5D0, 0xEAEDEC, 0xF6F8F7, 0xB4F5A8, 0xFFB8A6 },
            { "Ink Azure",          false, 0x070F1B, 0x091323, 0x0A1526, 0x0B192D, 0x0F213C, 0x163159, 0x5B8CD6, 0x8FB8EE, 0xA6BDE0, 0xDBE2EC, 0xF1F4F8, 0x3DB8FF, 0xFFA796 },
            { "Chalk Apricot",      true,  0xFBF3EE, 0xF8E9E1, 0xF6E2D7, 0xF3DBCD, 0xFCF7F4, 0xE6B294, 0xC1632D, 0xF2C6A8, 0x5D361F, 0x231913, 0x38271D, 0xFF9F5C, 0x8F1030 },
            { "Concrete Green",     true,  0xBACEB7, 0xB3C9B0, 0xADC5AA, 0xA8C1A4, 0xC6D6C3, 0x6E9868, 0x435D3F, 0xDDE8DA, 0x1D261C, 0x090B09, 0x151915, 0x74F000, 0x7A0C0C },
            { "Steel Turquoise",    false, 0x193043, 0x1C374C, 0x203E56, 0x22425C, 0x295070, 0x35668F, 0x71A2CA, 0x9CC6E8, 0xBED1E1, 0xE7ECF0, 0xF5F7F9, 0x3FDCC8, 0xFFB08F },
            { "Linen Meadow",       true,  0xFAF9F2, 0xF5F3E9, 0xF1EEE1, 0xECE9D8, 0xDCE4F9, 0xB9B59F, 0x5F7FB0, 0xB7CBF5, 0x2C3C62, 0x14161C, 0x0A3FB8, 0x78DC4A, 0xA3261C },
            { "Silver Lagoon",      true,  0xF5F8FC, 0xE1EBF5, 0xD5E3F1, 0xC4D8EB, 0xE9F0F8, 0x84ADD6, 0x3B76B1, 0xA9C9EE, 0x22384F, 0x10151A, 0x232F3B, 0x58A8F8, 0x9A1C1C },
        };
        for (auto& s : specs) v.push_back (build (s));
        for (auto& d : drawn) v.push_back (build (d));   // at the end, as the theme chosen is kept by its place (0032)
        std::rotate (v.begin() + 4, v.end() - 1, v.end());   // Silver Lagoon, where Porcelain was, so every other keeps its place
        v.reserve (v.size() + (size_t) mostOwn);   // what's there stays where it is as the user's own come and go
        return v;
    }();
    return all;
}
std::vector<Making> ownNow;
const char* keptName (const String& n)   // a palette's name, for as long as the player runs
{
    static std::set<std::string> all;
    return all.insert (n.toStdString()).first->c_str();
}
} // namespace

const std::vector<Palette>& palettes() { return everyPalette(); }
int builtIn()
{
    static const int n = (int) everyPalette().size();
    return n;
}

const Making::Said& Making::said (int role)
{
    static const Said all[] {
        { "window",     "Window",          "Behind the menus, the tabs and the settings." },
        { "editors",    "Lists",           "Behind the playlist, the library and the visualisers." },
        { "menus",      "Bars and Menus",  "Behind the transport, the message line, menus and tips." },
        { "lines",      "Lines",           "The lines between panels, and a chosen row." },
        { "buttons",    "Buttons",         "A button that's off." },
        { "highlight",  "Highlight",       "Whatever is on, and the track that's playing." },
        { "text",       "Text",            "Titles, names and other main words." },
        { "quietText",  "Second Text",     "Labels, counts and other small words." },
        { "warnings",   "Warning Text",    "Words that warn." },
        { "playhead",   "Position",        "The line that shows where the track is." },
        { "recording",  "Clipping",        "A meter that clips." },
        { "armAudio",   "Audio Armed",     "In Kalibre: a track ready to record audio." },
        { "armMidi",    "Right Channel",   "The oscilloscope's second line. In Kalibre: a track ready to record MIDI." },
        { "meter",      "Meters",          "A meter at a safe level, and the visualisers." },
        { "loud",       "Loud Meters",     "A meter close to its top." },
    };
    static_assert (std::size (all) == (size_t) count);
    return all[(size_t) jlimit (0, (int) count - 1, role)];
}

Palette made (const Making& m)
{
    const auto of = [&m] (Making::Role r) { return m.colours[(size_t) r].withAlpha (1.0f); };
    const auto rgb = [] (Colour c) { return (uint32) (c.getARGB() & 0xffffffu); };
    const Colour white (0xffffffffu), black (0xff000000u);
    // Dark words or light ones, whichever read better on the window; and every ground then far enough from them.
    const bool light = contrast (black, of (Making::window)) >= contrast (white, of (Making::window));
    const auto behind = [&] (Colour c)
    {
        const Colour words = light ? black : white, far = light ? white : black;
        for (int i = 0; i < 100 && contrast (words, c) < 8.0; ++i) c = c.interpolatedWith (far, 0.04f);
        return c;
    };
    const Colour ground = behind (of (Making::window)), roll = behind (of (Making::editors));
    const Drawn d { keptName (m.name), light, rgb (roll), rgb (behind (roll.interpolatedWith (ground, 0.35f))), rgb (behind (roll.interpolatedWith (ground, 0.6f))),
                    rgb (ground), rgb (behind (of (Making::menus))), rgb (of (Making::lines)), rgb (ground.interpolatedWith (of (Making::words), 0.5f)), rgb (of (Making::buttons)),
                    rgb (of (Making::quietWords)), rgb (of (Making::words)), rgb (of (Making::line)), rgb (of (Making::highlight)), rgb (of (Making::warnings)) };
    Palette p = build (d);
    p.playhead = p.focusRing = reach (reach (p.playhead, p.roll, 4.6), p.ground, 4.6);
    p.warn = of (Making::recording);
    p.armAudio = of (Making::armAudio); p.armMidi = of (Making::armMidi);
    p.meterGreen = of (Making::meter); p.meterAmber = of (Making::loud);
    p = readable (p);
    p.focusRing = p.playhead;
    // A chosen row is filled with the lines' colour, and has words on it.
    for (int i = 0; i < 100 && contrast (p.text, p.rule) < 7.1; ++i) p.rule = p.rule.interpolatedWith (light ? white : black, 0.04f);
    return p;
}

Making makingOf (const Palette& p)
{
    Making m;
    m.name = p.name;
    m.colours = { p.ground, p.roll, p.raised, p.rule, p.control, p.accent, p.text, p.textSecondary, p.warnText, p.playhead, p.warn, p.armAudio, p.armMidi, p.meterGreen, p.meterAmber };
    return m;
}

const std::vector<Making>& ownThemes() { return ownNow; }
void setOwnThemes (std::vector<Making> all)
{
    const int kalibres = builtIn();
    if ((int) all.size() > mostOwn) all.resize ((size_t) mostOwn);
    ownNow = std::move (all);
    auto& v = everyPalette();
    v.resize ((size_t) kalibres);
    for (auto& m : ownNow) v.push_back (made (m));
    if (paletteNow >= (int) v.size()) paletteNow = 0;
}

int currentPalette() { return paletteNow; }

int paletteKept (const String& name, int place)
{
    const auto& all = palettes();
    for (size_t i = 0; i < all.size(); ++i) if (name == all[i].name) return (int) i;
    // Places 11 to 14 were four themes since taken out: not the ones there now.
    return name.isEmpty() && place > 0 && place < 11 ? place : 0;
}

Colour fade (Colour c, float depth)
{
    return palettes()[(size_t) paletteNow].light ? c.interpolatedWith (ground, 0.9f * (1.0f - depth)) : c.withMultipliedBrightness (depth);
}

Colour veil()
{
    return palettes()[(size_t) paletteNow].light ? textSecondary.withAlpha (0.22f) : ink.withAlpha (0.45f);
}

Colour warnOnRaised() { return reach (warnText, raised, 7.1); }

Colour underWords (Colour c, float depth, Colour words)
{
    return reach (fade (c, depth), words, 7.1);
}

void usePalette (int index)
{
    const auto& all = palettes();
    index = jlimit (0, (int) all.size() - 1, index);
    paletteNow = index;
    const auto& p = all[(size_t) index];
    accent = p.accent; control = p.control; ground = p.ground; ink = p.ink;
    controlHover = p.controlHover; controlHeld = p.controlHeld; accentHover = p.accentHover; accentHeld = p.accentHeld;
    armAudio = p.armAudio; armMidi = p.armMidi;
    roll = p.roll; sunken = p.sunken; lane = p.lane; frameHover = p.frameHover; raised = p.raised; rule = p.rule;
    scrollGrab = p.scrollGrab; edge = p.edge; playhead = p.playhead;
    text = p.text; textSecondary = p.textSecondary; textOnRaised = p.textOnRaised; warnText = p.warnText; focusRing = p.focusRing;
    warn = p.warn; meterGreen = p.meterGreen; meterAmber = p.meterAmber;
    rowWhite = p.rowWhite; rowBlack = p.rowBlack; rowInScale = p.rowInScale; rowRoot = p.rowRoot;
    // What JUCE draws, and every window, drawn again.
    if (auto* look = dynamic_cast<LookAndFeel*> (&juce::LookAndFeel::getDefaultLookAndFeel())) look->useThemeColours();
    auto& desktop = Desktop::getInstance();
    for (int i = 0; i < desktop.getNumComponents(); ++i)
        if (auto* comp = desktop.getComponent (i))
        {
            if (auto* w = dynamic_cast<ResizableWindow*> (comp)) w->setBackgroundColour (ground);
            comp->sendLookAndFeelChange();
            comp->repaint();
        }
}
void setScale (float s) { textScale = jlimit (textSizes().front() / 100.0f, textSizes().back() / 100.0f, s); }

double luminance (Colour c)
{
    auto lin = [] (uint8 v)
    {
        const auto s = v / 255.0;
        return s <= 0.04045 ? s / 12.92 : std::pow ((s + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * lin (c.getRed()) + 0.7152 * lin (c.getGreen()) + 0.0722 * lin (c.getBlue());
}

double contrast (Colour a, Colour b)
{
    auto la = luminance (a), lb = luminance (b);
    if (la < lb) std::swap (la, lb);
    return (la + 0.05) / (lb + 0.05);
}

Font font (float points, bool bold)
{
    auto f = Font (FontOptions().withPointHeight (points * textScale));
    return bold ? f.boldened() : f;
}

void drawFocusRing (Graphics& g, Rectangle<float> area, float radius)
{
    g.setColour (focusRing);
    const auto w = (float) focusRingWidth;
    g.drawRoundedRectangle (area.reduced (w * 0.5f), radius, w);
}

String wrapTip (const String& text)
{
    StringArray lines;
    for (auto& paragraph : StringArray::fromLines (text))
    {
        String line;
        for (auto& word : StringArray::fromTokens (paragraph, " ", ""))
        {
            if (line.isNotEmpty() && line.length() + 1 + word.length() > tooltipColumns)
            {
                lines.add (line);
                line.clear();
            }
            line << (line.isEmpty() ? "" : " ") << word;
        }
        lines.add (line);
    }
    return lines.joinIntoString ("\n");
}

//==============================================================================
LookAndFeel::LookAndFeel() { useThemeColours(); }

void LookAndFeel::useThemeColours()
{
    auto scheme = palettes()[(size_t) currentPalette()].light ? getLightColourScheme() : getDarkColourScheme();
    scheme.setUIColour (ColourScheme::windowBackground, ground);
    scheme.setUIColour (ColourScheme::widgetBackground, sunken);
    scheme.setUIColour (ColourScheme::menuBackground, raised);
    scheme.setUIColour (ColourScheme::outline, rule);
    scheme.setUIColour (ColourScheme::defaultText, text);
    scheme.setUIColour (ColourScheme::defaultFill, control);
    scheme.setUIColour (ColourScheme::highlightedText, text);
    scheme.setUIColour (ColourScheme::highlightedFill, rule);
    scheme.setUIColour (ColourScheme::menuText, text);
    setColourScheme (scheme);

    setColour (ResizableWindow::backgroundColourId, ground);
    setColour (DocumentWindow::textColourId, text);
    setColour (TextButton::buttonColourId, control);
    setColour (TextButton::buttonOnColourId, accent);
    setColour (TextButton::textColourOffId, ink);
    setColour (TextButton::textColourOnId, ink);
    setColour (ToggleButton::textColourId, text);
    setColour (ToggleButton::tickColourId, ink);
    setColour (ToggleButton::tickDisabledColourId, edge);
    setColour (Label::textColourId, text);
    setColour (PopupMenu::backgroundColourId, raised);
    setColour (PopupMenu::textColourId, text);
    setColour (PopupMenu::headerTextColourId, textOnRaised);
    setColour (PopupMenu::highlightedBackgroundColourId, rule);
    setColour (PopupMenu::highlightedTextColourId, text);
    setColour (TooltipWindow::backgroundColourId, raised);
    setColour (TooltipWindow::textColourId, text);
    setColour (TooltipWindow::outlineColourId, rule);
    setColour (ScrollBar::thumbColourId, scrollGrab);
    setColour (ScrollBar::trackColourId, sunken);
    setColour (AlertWindow::backgroundColourId, raised);
    setColour (AlertWindow::textColourId, text);
    setColour (AlertWindow::outlineColourId, rule);
    setColour (ComboBox::backgroundColourId, control);
    setColour (ComboBox::textColourId, ink);
    setColour (ComboBox::arrowColourId, ink);
    setColour (ComboBox::outlineColourId, edge);
    setColour (TextEditor::backgroundColourId, sunken);
    setColour (TextEditor::textColourId, text);
    setColour (TextEditor::outlineColourId, edge);
    setColour (TextEditor::focusedOutlineColourId, focusRing);
    setColour (TextEditor::highlightColourId, rule);
    setColour (CaretComponent::caretColourId, text);
    setColour (Slider::thumbColourId, control);
    setColour (Slider::trackColourId, rule);
    setColour (Slider::backgroundColourId, sunken);
    setColour (Slider::textBoxTextColourId, text);
    setColour (Slider::textBoxBackgroundColourId, sunken);
    setColour (Slider::textBoxOutlineColourId, rule);
    setColour (Slider::rotarySliderFillColourId, control);
    setColour (Slider::rotarySliderOutlineColourId, rule);
    setColour (ListBox::backgroundColourId, sunken);
    setColour (ListBox::outlineColourId, rule);
    setColour (ListBox::textColourId, text);
    setColour (TreeView::backgroundColourId, sunken);
    setColour (TreeView::selectedItemBackgroundColourId, rule);
    setColour (TableHeaderComponent::backgroundColourId, raised);
    setColour (TableHeaderComponent::textColourId, text);
    setColour (TableHeaderComponent::outlineColourId, rule);
    setColour (TabbedButtonBar::tabOutlineColourId, rule);
    setColour (TabbedButtonBar::frontOutlineColourId, rule);
    setColour (FileTreeComponent::highlightColourId, rule);
    setColour (DirectoryContentsDisplayComponent::highlightColourId, rule);
    setColour (DirectoryContentsDisplayComponent::textColourId, text);
    setColour (ProgressBar::backgroundColourId, sunken);
    setColour (ProgressBar::foregroundColourId, control);
}

Font LookAndFeel::getTextButtonFont (TextButton&, int) { return font(); }
Font LookAndFeel::getLabelFont (Label& l) { return l.getFont().withHeight (l.getFont().getHeight()); }

int LookAndFeel::getTextButtonWidthToFitText (TextButton& b, int buttonHeight)
{
    const auto w = GlyphArrangement::getStringWidthInt (font(), b.getButtonText());
    return jmax (buttonHeight, w + 2 * px (buttonPadding));
}

void LookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour& base, bool highlighted, bool down)
{
    const auto on = b.getToggleState();
    // A button may have an "on" colour of its own (an armed track's, decision 0064).
    const auto own = b.getProperties()["onColour"];
    const bool ownOn = on && ! own.isVoid();
    const auto onFill = ownOn ? Colour ((uint32) (int64) own) : accent;
    auto fill = on ? onFill : (base == findColour (TextButton::buttonColourId) ? control : base);
    if (! b.isEnabled()) fill = rule;
    else if (down) fill = on ? (ownOn ? onFill.darker (0.2f) : accentHeld) : controlHeld;
    else if (highlighted) fill = on ? (ownOn ? onFill.brighter (0.08f) : accentHover) : (fill == control ? controlHover : fill.brighter (0.1f));

    const auto area = b.getLocalBounds().toFloat().reduced (1.0f);
    const auto radius = jmin (cornerRadius, area.getHeight() * 0.3f);
    g.setColour (fill);
    g.fillRoundedRectangle (area, radius);
    // A second "on" colour fills the right half (armed for audio and MIDI, decision 0065).
    if (const auto second = b.getProperties()["onColour2"]; ownOn && ! second.isVoid() && b.isEnabled())
    {
        Colour two ((uint32) (int64) second);
        if (down) two = two.darker (0.2f); else if (highlighted) two = two.brighter (0.08f);
        g.saveState();
        g.reduceClipRegion (area.withLeft (area.getCentreX()).toNearestInt());
        g.setColour (two);
        g.fillRoundedRectangle (area, radius);
        g.restoreState();
    }
    if (b.hasKeyboardFocus (false)) drawFocusRing (g, area, radius);
}

void LookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    const auto f = font (b.getHeight() < px (24) ? smallPoints : bodyPoints);
    g.setFont (f);
    g.setColour (b.isEnabled() ? ink : edge);
    const auto area = b.getLocalBounds();
    g.drawText (b.getButtonText(), area.reduced (2, 0), Justification::centred, true);
    // No bar under a chosen button's label: the user didn't want it (16 November).
}

void LookAndFeel::drawTickBox (Graphics& g, Component& c, float x, float y, float w, float h, bool ticked, bool enabled,
                               bool highlighted, bool)
{
    Rectangle<float> box (x, y, w, h);
    g.setColour (ticked ? accent : (highlighted ? frameHover : sunken));
    g.fillRoundedRectangle (box, 3.0f);
    g.setColour (ticked ? accentHeld : edge);
    g.drawRoundedRectangle (box.reduced (0.5f), 3.0f, 1.0f);
    if (ticked)
    {
        Path p;
        p.startNewSubPath (box.getX() + w * 0.22f, box.getCentreY());
        p.lineTo (box.getX() + w * 0.43f, box.getBottom() - h * 0.25f);
        p.lineTo (box.getRight() - w * 0.2f, box.getY() + h * 0.25f);
        g.setColour (enabled ? ink : edge);
        g.strokePath (p, PathStrokeType (2.0f));
    }
    if (c.hasKeyboardFocus (false)) drawFocusRing (g, box.expanded (3.0f), 4.0f);
}

void LookAndFeel::drawToggleButton (Graphics& g, ToggleButton& b, bool highlighted, bool down)
{
    const auto boxSize = (float) jmin (px (16), b.getHeight() - 4);
    drawTickBox (g, b, 2.0f, ((float) b.getHeight() - boxSize) * 0.5f, boxSize, boxSize, b.getToggleState(), b.isEnabled(),
                 highlighted, down);
    g.setColour (b.isEnabled() ? text : textSecondary);
    g.setFont (font());
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().withTrimmedLeft (roundToInt (boxSize) + 8), Justification::centredLeft, 1);
}

Font LookAndFeel::getPopupMenuFont() { return font(); }

void LookAndFeel::drawPopupMenuBackgroundWithOptions (Graphics& g, int w, int h, const PopupMenu::Options&)
{
    g.fillAll (raised);
    g.setColour (rule);
    g.drawRect (0, 0, w, h, 1);
}

Font LookAndFeel::getMenuBarFont (MenuBarComponent&, int, const String&) { return font(); }

void LookAndFeel::drawMenuBarBackground (Graphics& g, int w, int h, bool, MenuBarComponent&)
{
    g.fillAll (ground);
    g.setColour (rule);
    g.fillRect (0, h - 1, w, 1);
}

void LookAndFeel::drawMenuBarItem (Graphics& g, int w, int h, int, const String& t, bool over, bool open, bool,
                                   MenuBarComponent& bar)
{
    if (open || over)
    {
        g.setColour (raised);
        g.fillRect (0, 0, w, h - 1);
    }
    g.setColour (text);
    g.setFont (getMenuBarFont (bar, 0, t));
    g.drawFittedText (t, 0, 0, w, h, Justification::centred, 1);
}

static TextLayout layoutTip (const String& t)
{
    AttributedString s;
    s.setJustification (Justification::topLeft);
    s.append (t, font(), text);
    TextLayout layout;
    layout.createLayoutWithBalancedLineLengths (s, 10000.0f);
    return layout;
}

Rectangle<int> LookAndFeel::getTooltipBounds (const String& tip, Point<int> pos, Rectangle<int> parent)
{
    const auto layout = layoutTip (tip);
    const auto w = (int) std::ceil (layout.getWidth()) + 20;
    const auto h = (int) std::ceil (layout.getHeight()) + 12;
    return Rectangle<int> (pos.x > parent.getCentreX() ? pos.x - (w + 12) : pos.x + 24,
                           pos.y > parent.getCentreY() ? pos.y - (h + 6) : pos.y + 6, w, h).constrainedWithin (parent);
}

void LookAndFeel::drawTooltip (Graphics& g, const String& t, int w, int h)
{
    const auto bounds = Rectangle<int> (w, h).toFloat();
    g.setColour (raised);
    g.fillRoundedRectangle (bounds, 4.0f);
    g.setColour (rule);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 4.0f, 1.0f);
    layoutTip (t).draw (g, bounds.reduced (10.0f, 6.0f));
}

void LookAndFeel::drawScrollbar (Graphics& g, ScrollBar&, int x, int y, int w, int h, bool vertical,
                                 int thumbStart, int thumbSize, bool over, bool down)
{
    g.setColour (sunken);
    g.fillRect (x, y, w, h);
    const auto thumb = vertical ? Rectangle<int> (x, thumbStart, w, thumbSize) : Rectangle<int> (thumbStart, y, thumbSize, h);
    g.setColour (down ? control : (over ? edge : scrollGrab));
    g.fillRoundedRectangle (thumb.toFloat().reduced (2.0f), 3.0f);
}

void LookAndFeel::drawCornerResizer (Graphics& g, int w, int h, bool over, bool dragging)
{
    g.setColour (dragging || over ? control : edge);
    for (float i = 0.3f; i < 1.0f; i += 0.3f)
        g.drawLine ((float) w * i, (float) h, (float) w, (float) h * i, 1.5f);
}

void LookAndFeel::drawStretchableLayoutResizerBar (Graphics& g, int w, int h, bool vertical, bool over, bool dragging)
{
    g.fillAll (ground);
    g.setColour (dragging ? control : (over ? edge : rule));
    if (vertical) g.fillRect (w / 2 - 1, 0, 2, h);
    else g.fillRect (0, h / 2 - 1, w, 2);
    // A grip in the middle, so it reads as something to drag.
    g.setColour (dragging || over ? control : edge);
    const auto c = Point<float> ((float) w * 0.5f, (float) h * 0.5f);
    for (int i = -1; i <= 1; ++i)
        g.fillEllipse (Rectangle<float> (3.0f, 3.0f).withCentre (vertical ? c.translated (0, (float) i * 6) : c.translated ((float) i * 6, 0)));
}

void LookAndFeel::drawComboBox (Graphics& g, int w, int h, bool down, int, int, int, int, ComboBox& box)
{
    const auto area = Rectangle<int> (w, h).toFloat().reduced (1.0f);
    const auto radius = jmin (cornerRadius, area.getHeight() * 0.3f);
    g.setColour (down ? controlHeld : (box.isMouseOver (true) ? controlHover : control));
    g.fillRoundedRectangle (area, radius);
    Path arrow;
    const auto ax = area.getRight() - 12.0f, ay = area.getCentreY();
    arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (ink);
    g.fillPath (arrow);
    if (box.hasKeyboardFocus (true)) drawFocusRing (g, area, radius);
}

Font LookAndFeel::getComboBoxFont (ComboBox& b) { return font (b.getHeight() < px (24) ? smallPoints : bodyPoints); }

void LookAndFeel::positionComboBoxText (ComboBox& box, Label& label)
{
    label.setBounds (4, 0, box.getWidth() - 22, box.getHeight());
    label.setFont (getComboBoxFont (box));
    label.setColour (Label::textColourId, ink);
}

void LookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                    Slider::SliderStyle style, Slider& s)
{
    const bool vertical = style == Slider::LinearVertical;
    const auto r = Rectangle<int> (x, y, w, h).toFloat();
    const float track = 4.0f;
    auto rail = vertical ? Rectangle<float> (track, r.getHeight()).withCentre (r.getCentre())
                         : Rectangle<float> (r.getWidth(), track).withCentre (r.getCentre());
    g.setColour (sunken);
    g.fillRoundedRectangle (rail, 2.0f);
    g.setColour (edge);
    g.drawRoundedRectangle (rail, 2.0f, 1.0f);
    const float thumbLong = 10.0f, thumbShort = vertical ? jmin (r.getWidth(), 22.0f) : jmin (r.getHeight(), 18.0f);
    auto thumb = vertical ? Rectangle<float> (thumbShort, thumbLong).withCentre ({ r.getCentreX(), pos })
                          : Rectangle<float> (thumbLong, thumbShort).withCentre ({ pos, r.getCentreY() });
    const bool held = s.isMouseButtonDown();
    g.setColour (held ? accent : (s.isMouseOver() ? controlHover : control));
    g.fillRoundedRectangle (thumb, 3.0f);
    g.setColour (ink);
    if (vertical) g.fillRect (thumb.withSizeKeepingCentre (thumb.getWidth() - 6.0f, 1.5f));
    else g.fillRect (thumb.withSizeKeepingCentre (1.5f, thumb.getHeight() - 6.0f));
    if (s.hasKeyboardFocus (false)) drawFocusRing (g, thumb.expanded (3.0f), 4.0f);
}

void LookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float start, float end, Slider& s)
{
    const auto r = Rectangle<int> (x, y, w, h).toFloat().reduced (3.0f);
    const auto size = jmin (r.getWidth(), r.getHeight());
    const auto c = r.getCentre();
    const auto radius = size * 0.5f;
    const auto angle = start + pos * (end - start);
    Path back;
    back.addCentredArc (c.x, c.y, radius - 2.0f, radius - 2.0f, 0.0f, start, end, true);
    g.setColour (rule);
    g.strokePath (back, PathStrokeType (3.0f, PathStrokeType::curved, PathStrokeType::rounded));
    // A pan knob fills from the centre.
    const bool centred = s.getMinimum() < 0 && s.getMaximum() > 0;
    const float from = centred ? (start + end) * 0.5f : start;
    Path value;
    value.addCentredArc (c.x, c.y, radius - 2.0f, radius - 2.0f, 0.0f, jmin (from, angle), jmax (from, angle), true);
    g.setColour (s.isMouseButtonDown() ? accent : control);
    g.strokePath (value, PathStrokeType (3.0f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (text);
    g.drawLine (c.x, c.y, c.x + (radius - 5.0f) * std::sin (angle), c.y - (radius - 5.0f) * std::cos (angle), 2.0f);
    if (s.hasKeyboardFocus (false)) drawFocusRing (g, r.withSizeKeepingCentre (size + 4, size + 4), size * 0.5f);
}

Label* LookAndFeel::createSliderTextBox (Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (font (smallPoints));
    l->setColour (Label::textColourId, text);
    l->setColour (Label::backgroundColourId, Colours::transparentBlack);
    l->setColour (Label::outlineColourId, Colours::transparentBlack);
    return l;
}

void LookAndFeel::fillTextEditorBackground (Graphics& g, int w, int h, TextEditor&)
{
    g.setColour (sunken);
    g.fillRoundedRectangle (Rectangle<int> (w, h).toFloat(), 4.0f);
}

void LookAndFeel::drawTextEditorOutline (Graphics& g, int w, int h, TextEditor& e)
{
    g.setColour (e.hasKeyboardFocus (true) ? focusRing : edge);
    g.drawRoundedRectangle (Rectangle<int> (w, h).toFloat().reduced (0.5f), 4.0f, e.hasKeyboardFocus (true) ? 2.0f : 1.0f);
}

//==============================================================================
HouseButton::HouseButton (const String& label, const String& tip, bool toggles) : TextButton (label)
{
    setMouseClickGrabsKeyboardFocus (false);
    setWantsKeyboardFocus (true);
    setClickingTogglesState (toggles);
    setTip (tip.isEmpty() ? label : tip);
}

void HouseButton::setTip (const String& tip)
{
    setTooltip (wrapTip (tip));
    setDescription (tip);
    setTitle (getButtonText().length() <= 2 ? tip.upToFirstOccurrenceOf (".", false, false) : getButtonText());
}

int HouseButton::idealWidth (int height)
{
    return getLookAndFeel().getTextButtonWidthToFitText (*this, px (height));
}

void HouseButton::focusGained (FocusChangeType how)
{
    byKeyboard = how == focusChangedByTabKey;
    TextButton::focusGained (how);
}

void HouseButton::focusLost (FocusChangeType how)
{
    byKeyboard = false;
    TextButton::focusLost (how);
}

void HouseButton::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() && onRightClick) { onRightClick(); return; }
    juce::TextButton::mouseDown (e);
}

void HouseButton::mouseUp (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() && onRightClick) return;
    juce::TextButton::mouseUp (e);
}

bool HouseButton::keyPressed (const KeyPress& key)
{
    if (key == KeyPress::spaceKey || key == KeyPress::returnKey)
    {
        if (byKeyboard && isEnabled()) { triggerClick(); return true; }
        return false;   // the window's: Play, Go to the Start
    }
    if (key == KeyPress::escapeKey && hasKeyboardFocus (false)) { giveAwayKeyboardFocus(); return true; }
    return TextButton::keyPressed (key);
}

} // namespace kp::theme

namespace kp::ui
{
static juce::Component::SafePointer<juce::Component> hostComponent, aboveQuestions;

void setHost (juce::Component* c) { hostComponent = c; }
juce::Component* host() { return hostComponent.getComponent(); }
void setQuestionsBelow (juce::Component* c) { aboveQuestions = c; }

juce::Rectangle<int> questionBounds (juce::Rectangle<int> host, juce::Rectangle<int> above, juce::Rectangle<int> question)
{
    // Near the top, across the middle (the musician's choice: a plug-in's window
    // lower down covered the Save question): just under the top bar.
    const int top = above.isEmpty() ? host.getY() + 24 : above.getBottom() + 12;
    auto r = question.withCentre ({ host.getCentreX(), 0 }).withY (top);
    if (r.getBottom() > host.getBottom()) r.setY (juce::jmax (host.getY(), host.getBottom() - r.getHeight()));
    return r;
}

namespace
{
// Plug-ins' windows step aside while a question is asked: on the Mac each is a
// native view, drawn over anything Kalibre draws, so it could cover the
// question ("Save the changes?" when quitting) with no way to bring it forward.
struct PluginsAside : public juce::ModalComponentManager::Callback
{
    std::unique_ptr<juce::ModalComponentManager::Callback> inner;
    std::vector<juce::Component::SafePointer<juce::Component>> hidden;

    void hideIn (juce::Component& c)
    {
        for (auto* child : c.getChildren())
        {
            if (! child->isVisible()) continue;
            // A plug-in's window, or what shows one in the rack (decision 0058:
            // on the Mac that holds it in a native view of its own, outside this tree).
            if (dynamic_cast<juce::AudioProcessorEditor*> (child) != nullptr)
            {
                child->setVisible (false);
                hidden.emplace_back (child);
            }
            else hideIn (*child);
        }
    }

    // Plug-ins moved into windows of their own (0056) step aside too: they're in
    // front of Kalibre's window, wherever on the screen the question is.
    void hideOwnWindows()
    {
        auto& desktop = juce::Desktop::getInstance();
        for (int i = 0; i < desktop.getNumComponents(); ++i)
            if (auto* w = dynamic_cast<juce::DocumentWindow*> (desktop.getComponent (i)))
                if (w->isVisible() && dynamic_cast<juce::AudioProcessorEditor*> (w->getContentComponent()) != nullptr)
                {
                    w->setVisible (false);
                    hidden.emplace_back (w);
                }
    }

    void modalStateFinished (int result) override
    {
        for (auto& h : hidden) if (h) h->setVisible (true);
        if (inner) inner->modalStateFinished (result);
    }
};
} // namespace

void present (juce::AlertWindow* w, juce::ModalComponentManager::Callback* cb, bool deleteWhenDismissed)
{
    auto aside = std::make_unique<PluginsAside>();
    aside->inner.reset (cb);
    if (auto* h = host())
    {
        aside->hideIn (*h);
        aside->hideOwnWindows();
        h->addAndMakeVisible (w);
        w->setAlwaysOnTop (true);
        auto* a = aboveQuestions.getComponent();
        const auto above = a != nullptr && a->isVisible() && h->isParentOf (a) ? h->getLocalArea (a, a->getLocalBounds()) : juce::Rectangle<int>();
        w->setBounds (questionBounds (h->getLocalBounds(), above, w->getBounds()));
    }
    w->enterModalState (true, aside.release(), deleteWhenDismissed);
    // A field to type in is ready, its text chosen, so typing replaces it:
    // otherwise the keys went to the window's shortcuts (the UAT typed a
    // section's name, and R started recording, decision 0133).
    for (auto* child : w->getChildren())
        if (auto* field = dynamic_cast<juce::TextEditor*> (child); field != nullptr && field->isVisible())
        {
            field->grabKeyboardFocus();
            field->selectAll();
            break;
        }
}
} // namespace kp::ui
