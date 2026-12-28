// The twenty themes (0032), View > Theme Manager... and the Theme Creator in it (0033).
#include "AppTestHelpers.h"
#include "Check.h"
#include "Commands.h"
#include "MainComponent.h"
#include "ThemeManager.h"

#include <cstdlib>

using namespace kp;
using juce::String;
using theme::Making;

namespace
{
struct Look   // the app's look, and the first theme again afterwards
{
    Look() { juce::LookAndFeel::setDefaultLookAndFeel (&look); theme::usePalette (0); }
    ~Look() { theme::setOwnThemes ({}); theme::usePalette (0); theme::setScale (1.0f); juce::LookAndFeel::setDefaultLookAndFeel (nullptr); }
    theme::LookAndFeel look;
};

Making some (const String& name, juce::uint32 window = 0xff402030, juce::uint32 highlight = 0xff30ffd0)
{
    auto m = theme::makingOf (theme::palettes()[0]);
    m.name = name;
    m.colours[Making::window] = theme::Colour (window);
    m.colours[Making::highlight] = theme::Colour (highlight);
    return m;
}

void everyComponent (juce::Component& c, const std::function<void (juce::Component&)>& f)
{
    f (c);
    for (auto* k : c.getChildren()) everyComponent (*k, f);
}

juce::Component* called (juce::Component& in, const String& title)
{
    juce::Component* found = nullptr;
    everyComponent (in, [&] (juce::Component& c) { if (c.isVisible() && c.getTitle() == title && dynamic_cast<juce::Label*> (&c) == nullptr) found = &c; });
    return found;
}

theme::HouseButton* button (juce::Component& in, const char* words)
{
    theme::HouseButton* found = nullptr;
    everyComponent (in, [&] (juce::Component& c) { if (auto* b = dynamic_cast<theme::HouseButton*> (&c); b && b->isVisible() && b->getButtonText() == String::fromUTF8 (words)) found = b; });
    return found;
}

void press (juce::Component& c, juce::Point<float> at)
{
    const juce::MouseEvent e (juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier, 1.0f, 0, 0, 0, 0,
                              &c, &c, juce::Time::getCurrentTime(), at, juce::Time::getCurrentTime(), 1, false);
    c.mouseDown (e);
    c.mouseDrag (e);
    c.mouseUp (e);
}

void keep (juce::Component& c, const char* name)
{
    if (const char* to = std::getenv ("KP_TEST_PICTURES"); to && *to)
    {
        juce::FileOutputStream os (juce::File (String (to)).getChildFile (String (name) + ".png"));
        os.setPosition (0);
        os.truncate();
        juce::PNGImageFormat().writeImageToStream (c.createComponentSnapshot (c.getLocalBounds(), true, 2.0f), os);
    }
}

bool reads (const theme::Palette& p, const String& which)
{
    bool good = true;
    const auto ok = [&] (theme::Colour a, theme::Colour b, double least, const char* what)
    {
        if (theme::contrast (a, b) >= least) return;
        std::printf ("    %s, %s: %.2f\n", which.toRawUTF8(), what, theme::contrast (a, b));
        good = false;
    };
    for (auto bg : { p.ground, p.roll, p.sunken, p.raised, p.lane }) ok (p.text, bg, 7.0, "text");
    for (auto bg : { p.ground, p.roll, p.sunken, p.lane }) ok (p.textSecondary, bg, 7.0, "second text");
    ok (p.textOnRaised, p.raised, 7.0, "second text on a menu");
    ok (p.warnText, p.ground, 7.0, "warning");
    for (auto bg : { p.control, p.accent, p.accentHover, p.armAudio, p.armMidi }) ok (p.ink, bg, 7.0, "a button's words");
    ok (p.ink, p.controlHeld, 4.5, "a held button's words");
    ok (p.edge, p.ground, 3.0, "edges");
    ok (p.scrollGrab, p.sunken, 3.0, "scroll bars");
    return good;
}
} // namespace

TEST ("themes (0032): twenty, every word 7:1 in each, a chosen row's too; the choice is kept by its name, and an earlier version's by its place")
{
    Look look;
    CHECK_EQ (theme::builtIn(), 20);
    CHECK_EQ (String (theme::palettes()[0].name), String ("Midnight Yellow"));
    CHECK_EQ (String (theme::palettes()[4].name), String ("Silver Lagoon"));
    for (int i = 0; i < theme::builtIn(); ++i)
    {
        const auto& p = theme::palettes()[(size_t) i];
        CHECK (reads (p, p.name));
        theme::usePalette (i);
        CHECK (theme::contrast (theme::text, theme::chosenRow()) >= 7.0);
        CHECK (theme::chosenRow() != theme::roll);
        CHECK (theme::contrast (theme::warnOnRaised(), theme::raised) >= 7.0);   // the message line
        for (int j = 0; j < i; ++j) CHECK (theme::palettes()[(size_t) j].ground != p.ground);
    }
    CHECK_EQ (theme::paletteKept ("Slate Mint", 0), 14);
    CHECK_EQ (theme::paletteKept ("No Longer Here", 14), 0);
    CHECK_EQ (theme::paletteKept ("Porcelain", 4), 0);   // taken out
    CHECK_EQ (theme::paletteKept ("", 4), 4);        // from 0.4.0, which kept only the place
    CHECK_EQ (theme::paletteKept ("", 14), 0);
}

TEST ("theme manager (0033): whatever colours are chosen, every word reads, in two thousand themes made at random")
{
    std::uint32_t seed = 12345;
    const auto next = [&seed] { seed = seed * 1664525u + 1013904223u; return seed >> 8; };
    int light = 0;
    for (int i = 0; i < 2000; ++i)
    {
        Making m;
        m.name = "Random";
        for (auto& c : m.colours) c = theme::Colour (0xff000000u | next());
        if (i % 4 == 1) for (auto& c : m.colours) c = theme::Colour (0xff000000u | (0x010101u * (next() & 255u)));   // greys
        if (i == 2) m.colours.fill (theme::Colour (0xff000000u));
        if (i == 6) m.colours.fill (theme::Colour (0xffffffffu));
        if (i == 10) m.colours.fill (theme::Colour (0xff777777u));
        const auto p = theme::made (m);
        light += p.light;
        const bool good = reads (p, "theme " + String (i)) && theme::contrast (p.text, p.rule) >= 7.0;
        CHECK (good);
        if (! good) return;
    }
    CHECK (light > 200 && light < 1800);
}

TEST ("theme manager (0033): a theme's file gives it back; broken ones are left out, copied ones get a name of their own, and Kalibre's own files are read")
{
    Look look;
    themefiles::useFolder (test::scratch().getChildFile ("themes-files"));
    for (auto& p : theme::palettes())
    {
        const auto m = theme::makingOf (p);
        const auto back = themefiles::read (themefiles::text (m));
        CHECK (back.has_value());
        if (back) CHECK (*back == m);
        CHECK (theme::made (m).light == p.light);
    }
    CHECK (! themefiles::read ("").has_value());
    CHECK (! themefiles::read ("Something else\nname X\n").has_value());
    CHECK (! themefiles::read ("Kalibre theme 1\nwindow #102030\n").has_value());   // no name
    const auto part = themefiles::read ("Kalibre theme 1\nname Part\nwindow #102030\nmenus nonsense\nlater #ffffff\n");
    CHECK (part.has_value());
    if (part) { CHECK (part->colours[Making::window] == theme::Colour (0xff102030)); CHECK (part->colours[Making::menus] == theme::palettes()[0].raised); }

    const auto cafe = some (String::fromUTF8 ("Caf\xc3\xa9: A/B"));
    CHECK (themefiles::save (cafe));
    CHECK (themefiles::save (some ("Another")));
    themefiles::folder().getChildFile ("Broken.kalibretheme").replaceWithText ("not one");
    auto all = themefiles::load();
    CHECK_EQ (all.size(), (size_t) 2);
    if (all.size() == 2) { CHECK_EQ (all[0].name, String ("Another")); CHECK (all[1] == cafe); }
    themefiles::folder().getChildFile ("Copy.kalibretheme").replaceWithText (themefiles::text (some ("Obsidian")));
    all = themefiles::load();
    CHECK_EQ (all.size(), (size_t) 3);
    theme::setOwnThemes (all);
    CHECK_EQ (themefiles::freeName ("Obsidian"), String ("Obsidian 2"));
    CHECK_EQ (themefiles::freeName ("another"), String ("another 2"));
    CHECK_EQ (themefiles::freeName ("  "), String ("My Theme"));
    CHECK (themefiles::remove (cafe.name));
    CHECK_EQ (themefiles::load().size(), (size_t) 2);

    // One that can't be written is said, never thought kept.
    const auto blocked = test::scratch().getChildFile ("themes-blocked");
    blocked.replaceWithText ("a file, where the folder would be");
    themefiles::useFolder (blocked);
    CHECK (! themefiles::save (some ("Nowhere")));
}

TEST ("theme manager (0033): every theme's a picture; a click uses it and it's kept; New Theme, a colour picked, a name and Save make one; Edit, Cancel and Delete")
{
    Look look;
    const auto dir = test::scratch().getChildFile ("settings-themes");
    {
        Controller c (dir, false);
        useKeptTheme (c.settings);
        MainComponent main (c);
        ThemeManagerView v (main.ctx);
        v.setSize (920, 640);
        for (int i = 0; i < theme::builtIn(); ++i) CHECK (called (v, theme::palettes()[(size_t) i].name) != nullptr);
        keep (v, "theme-manager");
        auto* lagoon = called (v, "Silver Lagoon");
        CHECK (lagoon != nullptr);
        if (lagoon) press (*lagoon, { 20, 20 });
        CHECK_EQ (theme::currentPalette(), 4);
        CHECK_EQ (c.settings.get ("themeName"), String ("Silver Lagoon"));
        CHECK_EQ (c.settings.getInt ("theme", -1), 4);   // 0.4.0 has a light one there too
        keep (v, "theme-manager-light");
        CHECK (button (v, "Edit\xe2\x80\xa6") != nullptr && ! button (v, "Edit\xe2\x80\xa6")->isEnabled());   // Kalibre's own stay
        CHECK (button (v, "Delete\xe2\x80\xa6") != nullptr && ! button (v, "Delete\xe2\x80\xa6")->isEnabled());

        v.newTheme();
        CHECK (v.making() && ! v.changed());
        CHECK (theme::ground == theme::palettes()[4].ground);
        CHECK (called (v, "Audio Armed") == nullptr);   // the player has none
        auto* picker = called (v, "Colour Picker");
        CHECK (picker != nullptr && picker->getWidth() > 150 && picker->getHeight() > 150);
        if (picker == nullptr) return;
        press (*picker, { (float) picker->getWidth() * 0.6f, (float) picker->getHeight() * 0.65f });
        CHECK (v.changed());
        CHECK (v.beingMade()->colours[Making::window] != theme::palettes()[4].ground);
        CHECK (theme::ground == theme::palettes()[(size_t) theme::builtIn()].ground);
        CHECK (theme::contrast (theme::text, theme::ground) >= 7.0);
        CHECK_EQ (c.settings.get ("themeName"), String ("Silver Lagoon"));   // not kept until it's saved
        v.choose (Making::highlight);
        v.setColour (theme::Colour (0xffFF50C0), true);
        keep (v, "theme-creator");
        auto* name = dynamic_cast<juce::TextEditor*> (called (v, "Theme Name"));
        CHECK (name != nullptr);
        if (name) name->setText ("Obsidian", juce::sendNotificationSync);   // taken: the next free
        if (name) name->onTextChange();
        CHECK (v.save());
        CHECK (! v.making());
        CHECK_EQ (c.messageText, String ("Theme saved: Obsidian 2."));
        CHECK_EQ (theme::currentPalette(), theme::builtIn());
        const auto kept = themefiles::load();
        CHECK_EQ (kept.size(), (size_t) 1);
        if (kept.size() == 1) CHECK (kept[0].colours[Making::highlight] == theme::Colour (0xffFF50C0));
        CHECK (called (v, "Obsidian 2") != nullptr);
        keep (v, "theme-manager-own");

        // Changed and named again: one file still. Cancelled: as it was.
        v.edit();
        CHECK (v.making());
        v.choose (Making::buttons);
        v.setColour (theme::Colour (0xffC0E0FF), true);
        if (name) { name->setText ("Mine", false); name->onTextChange(); }
        CHECK (v.save());
        CHECK_EQ (themefiles::load().size(), (size_t) 1);
        const auto renamed = themefiles::load();
        CHECK (renamed.size() == 1 && renamed[0].name == "Mine");
        const auto mine = theme::control;
        v.edit();
        v.choose (Making::buttons);
        v.setColour (theme::Colour (0xff50FF50), true);
        CHECK (theme::control != mine);
        v.cancel();
        CHECK (theme::control == mine);
        v.newTheme();
        v.setColour (theme::Colour (0xff303000), true);
        v.cancel();
        CHECK_EQ (theme::ownThemes().size(), (size_t) 1);
        CHECK (theme::control == mine);
    }
    theme::setOwnThemes ({});
    theme::usePalette (0);
    {
        // The player opened again: the user's theme is there, and in use.
        Controller c (dir, false);
        useKeptTheme (c.settings);
        CHECK_EQ (String (theme::palettes()[(size_t) theme::currentPalette()].name), String ("Mine"));
        MainComponent main (c);
        ThemeManagerView v (main.ctx);
        v.setSize (920, 640);
        v.deleteTheme();
        CHECK_EQ (themefiles::load().size(), (size_t) 0);
        CHECK_EQ (theme::currentPalette(), 0);
        CHECK (called (v, "Mine") == nullptr);
    }
}

TEST ("theme manager (0033): it opens from the View menu; closing asks when there's something to save; quitting in the middle keeps what was made")
{
    Look look;
    const auto dir = test::scratch().getChildFile ("settings-themes-window");
    {
        Controller c (dir, false);
        useKeptTheme (c.settings);
        MainComponent main (c);
        const auto view = [] () -> ThemeManagerView*
        {
            auto& d = juce::Desktop::getInstance();
            for (int i = d.getNumComponents(); --i >= 0;)
                if (auto* w = dynamic_cast<juce::DocumentWindow*> (d.getComponent (i)); w && w->isVisible())
                    if (auto* v = dynamic_cast<ThemeManagerView*> (w->getContentComponent())) return v;
            return nullptr;
        };
        const auto open = [&] { main.commands.invokeDirectly (cmd::themeManager, false); return view(); };
        const auto close = [&] { view()->findParentComponentOfClass<juce::DocumentWindow>()->closeButtonPressed(); };
        CHECK (open() != nullptr);
        if (view() == nullptr) return;
        close();                                    // nothing to save: it closes
        CHECK (test::waitFor ([&] { return view() == nullptr; }, 2000));

        open()->newTheme();
        view()->setColour (theme::Colour (0xff602040), true);
        const auto answer = [&] (int with)
        {
            CHECK (test::waitFor ([] { return juce::ModalComponentManager::getInstance()->getNumModalComponents() == 1; }, 2000));
            if (auto* asked = juce::ModalComponentManager::getInstance()->getModalComponent (0)) asked->exitModalState (with);
            test::waitFor ([] { return juce::ModalComponentManager::getInstance()->getNumModalComponents() == 0; }, 2000);
            test::waitFor ([] { return false; }, 50);
        };
        close();
        answer (0);                                 // Cancel: still being made
        CHECK (view() != nullptr && view()->making());
        close();
        answer (2);                                 // Don't Save
        CHECK (view() == nullptr);
        CHECK_EQ (theme::ownThemes().size(), (size_t) 0);
        CHECK_EQ (theme::currentPalette(), 0);

        open()->newTheme();
        view()->setColour (theme::Colour (0xff204060), true);
        CHECK_EQ (theme::ground.getARGB(), 0xff204060u);
    }   // the player quits
    theme::setOwnThemes ({});
    Controller c (dir, false);
    useKeptTheme (c.settings);
    CHECK_EQ (theme::ownThemes().size(), (size_t) 1);
    CHECK_EQ (theme::ground.getARGB(), 0xff204060u);
}

TEST ("theme manager (0033): nothing's cut off at its smallest or in larger text, and the keys go from one theme to the next")
{
    Look look;
    Controller c (test::scratch().getChildFile ("settings-themes-size"), false);
    useKeptTheme (c.settings);
    MainComponent main (c);
    for (const float text : { 1.0f, 1.5f })
    {
        theme::setScale (text);
        ThemeManagerView v (main.ctx);
        v.setSize (text > 1 ? 1140 : 760, text > 1 ? 720 : 480);
        for (const bool making : { false, true })
        {
            if (making) v.newTheme();
            everyComponent (v, [&] (juce::Component& k)
            {
                if (k.getParentComponent() != &v || ! k.isVisible()) return;
                CHECK (v.getLocalBounds().contains (k.getBounds()));
                if (auto* b = dynamic_cast<theme::HouseButton*> (&k)) CHECK (b->getWidth() >= b->idealWidth());
                if (auto* l = dynamic_cast<juce::Label*> (&k))
                {
                    juce::AttributedString s;
                    s.append (l->getText(), l->getFont());
                    juce::TextLayout t;
                    t.createLayout (s, (float) l->getWidth());
                    if (t.getHeight() > (float) l->getHeight() + 1) std::printf ("    \"%s\" at %.1f: %.0f in %d\n", l->getText().toRawUTF8(), text, t.getHeight(), l->getHeight());
                    CHECK (t.getHeight() <= (float) l->getHeight() + 1);
                }
            });
            if (making)
                for (int r = 0; r < Making::count; ++r)
                {
                    v.choose (r);
                    everyComponent (v, [&] (juce::Component& k)
                    {
                        auto* l = dynamic_cast<juce::Label*> (&k);
                        if (l == nullptr || l->getText() != Making::said (r).tip || ! Making::shown (r)) return;
                        juce::AttributedString s;
                        s.append (l->getText(), l->getFont());
                        juce::TextLayout t;
                        t.createLayout (s, (float) l->getWidth());
                        CHECK (t.getHeight() <= (float) l->getHeight() + 1);
                    });
                }
            keep (v, making ? (text > 1 ? "theme-creator-150" : "theme-creator-small") : (text > 1 ? "theme-manager-150" : "theme-manager-small"));
        }
        v.cancel();
    }
    theme::setScale (1.0f);
    ThemeManagerView v (main.ctx);
    v.setSize (920, 640);
    auto* first = called (v, "Midnight Yellow");
    CHECK (first != nullptr);
    if (first) { CHECK (first->keyPressed (juce::KeyPress (juce::KeyPress::rightKey))); CHECK_EQ (theme::currentPalette(), 1); }
}

TEST ("themes (0032): the transport's times and the message line's words read on their own lighter ground")
{
    Look look;
    Controller c (test::scratch().getChildFile ("settings-themes-raised"), false);
    for (int i = 0; i < theme::builtIn(); ++i)
    {
        theme::usePalette (i);
        MainComponent main (c);
        int times = 0;
        everyComponent (main, [&] (juce::Component& at)
        {
            auto* l = dynamic_cast<juce::Label*> (&at);
            if (l == nullptr || dynamic_cast<TransportBar*> (l->getParentComponent()) == nullptr) return;
            ++times;
            CHECK (theme::contrast (l->findColour (juce::Label::textColourId), theme::raised) >= 7.0);
        });
        CHECK (times > 0);
    }
    theme::usePalette (0);
}
