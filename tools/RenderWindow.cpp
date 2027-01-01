// Draws the real window into PNGs, one per layout and theme, so a change can
// be seen from Linux (Kalibre's decision 0023):
//   KPRender <folder>
#include "AppTestHelpers.h"
#include "Commands.h"
#include "Dialogs.h"
#include "HistoryView.h"
#include "MainComponent.h"
#include "QueueView.h"
#include "TagIO.h"
#include "ThemeManager.h"

using namespace kp;

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "renders"));
    out.getChildFile ("Every Theme").createDirectory();
    theme::LookAndFeel look;
    juce::LookAndFeel::setDefaultLookAndFeel (&look);

    // A small library to show.
    const auto music = test::scratch().getChildFile ("Music");
    struct Song { const char* artist; const char* album; const char* title; const char* date; const char* genre; };
    const Song songs[] = {
        { "Air", "Moon Safari", "La Femme d'Argent", "1998", "Electronic" }, { "Air", "Moon Safari", "Sexy Boy", "1998", "Electronic" },
        { "Air", "Moon Safari", "All I Need", "1998", "Electronic" }, { "Miles Davis", "Kind of Blue", "So What", "1959", "Jazz" },
        { "Miles Davis", "Kind of Blue", "Freddie Freeloader", "1959", "Jazz" }, { "Miles Davis", "Kind of Blue", "Blue in Green", "1959", "Jazz" },
        { "Radiohead", "OK Computer", "Airbag", "1997", "Rock" }, { "Radiohead", "OK Computer", "Paranoid Android", "1997", "Rock" },
        { "Daft Punk", "Discovery", "One More Time", "2001", "Electronic" }, { "Nina Simone", "Pastel Blues", "Sinnerman", "1965", "Jazz" },
    };
    int k = 0;
    for (auto& s : songs)
    {
        auto f = test::write (juce::String ("Music/") + s.artist + "/" + s.album + "/" + juce::String (++k).paddedLeft ('0', 2) + " " + s.title + ".flac",
                              test::fmt ("flac"), 44100, 44100 * 3, [] (int c, int i) { return test::sine (c, i) * (float) (0.6 + 0.4 * std::sin (i / 3000.0)); });
        juce::String e;
        tagio::write (f.getFullPathName().toStdString(),
                      { { "artist", { s.artist } }, { "album", { s.album } }, { "title", { s.title } }, { "date", { s.date } }, { "genre", { s.genre } },
                        { "tracknumber", { std::to_string (k) } } }, e);
    }

    Controller c (test::scratch().getChildFile ("settings"), false);
    c.addFolder (music);
    test::waitFor ([&] { return c.library.size() == std::size (songs) && ! c.scanning(); });
    c.addFiles (0, { music });
    test::waitFor ([&] { return c.jobs.running().empty(); });
    MainComponent main (c);
    main.setSize (1400, 860);
    c.choosePlaylist (0);
    c.playItem (0, 1);
    // Sound through the meters, as if heard.
    std::vector<float> l (512), r (512);
    test::waitFor ([&] { return c.player.bufferedFrames() > 20000; });
    for (int b = 0; b < 60; ++b) { c.player.renderForTest (l.data(), r.data(), 512); test::waitFor ([] { return false; }, 2); }
    test::waitFor ([&] { return c.nowPlayingTrack().has_value(); });
    c.setSelection ({ 1 });
    c.say ("Playing from the Default playlist.");

    auto snap = [&] (const juce::String& name)
    {
        test::waitFor ([] { return false; }, 200);
        auto img = main.createComponentSnapshot (main.getLocalBounds(), true, 2.0f);
        juce::FileOutputStream os (out.getChildFile (name + ".png"));
        os.setPosition (0);
        os.truncate();
        juce::PNGImageFormat().writeImageToStream (img, os);
        std::printf ("%s\n", out.getChildFile (name + ".png").getFullPathName().toRawUTF8());
    };
    int index = 0;
    for (auto& p : layout::presets())
    {
        main.layoutView().setLayout (p.root);
        snap (juce::String (++index) + " " + juce::String (p.name));
    }
    // The queue beside the playlist (0039), empty and with tracks in it.
    main.layoutView().setLayout (layout::presets().front().root);
    main.commands.invokeDirectly (cmd::showQueue, false);
    snap ("Queue Empty");
    c.addToQueue (0, { 6, 3, 9, 8 });
    if (auto* q = dynamic_cast<QueueView*> (main.layoutView().find ("queue"))) q->listForTests().selectRow (1);
    snap ("Queue");
    c.clearQueue();
    main.commands.invokeDirectly (cmd::showQueue, false);
    // What's been played (0040), over a few days; and the playlist on its own, with how often.
    main.commands.invokeDirectly (cmd::showHistory, false);
    snap ("History Empty");
    {
        const auto now = juce::Time::currentTimeMillis();
        const std::int64_t minute = 60000, day = 1440 * minute;
        const std::vector<std::pair<int, std::int64_t>> plays { { 8, 400 * day }, { 5, 9 * day }, { 6, 9 * day - 6 * minute }, { 2, 3 * day }, { 1, 3 * day - 5 * minute }, { 4, day }, { 8, day - 5 * minute }, { 0, 10 * minute }, { 8, 5 * minute } };
        for (auto [item, ago] : plays) c.plays.add (c.track (c.active().items[(size_t) item]), now - ago);
        for (auto& l : c.active().items) { Track t = c.track (l); c.plays.stamp (t); c.library.setPlays (t); }
        c.removeFromHistory ({});
    }
    if (auto* h = dynamic_cast<HistoryView*> (main.layoutView().find ("history"))) h->listForTests().selectRow (1);
    snap ("History");
    main.commands.invokeDirectly (cmd::showHistory, false);
    main.layoutView().setLayout (layout::presets()[1].root);
    snap ("Play Counts");
    main.layoutView().setLayout (layout::presets().front().root);
    main.layoutView().setEditing (true);
    snap ("Editing the Layout");
    main.layoutView().setEditing (false);
    main.setMini (true);
    main.setSize (MiniPlayer::size().x, MiniPlayer::size().y);
    snap ("Mini Player");
    main.setMini (false);
    main.setSize (1400, 860);
    theme::usePalette (4);
    main.layoutView().setLayout (layout::presets()[2].root);
    snap ("Theme Silver Lagoon");
    for (int k = 0; k < theme::builtIn(); ++k)
    {
        theme::usePalette (k);
        main.layoutView().setLayout (layout::presets()[2].root);
        snap (juce::String ("Every Theme/") + theme::palettes()[(size_t) k].name);
    }
    theme::usePalette (0);

    // A newer version said (0029), and a drive that's away (0024).
    main.layoutView().setLayout (layout::presets().front().root);
    c.say ({});
    c.heardAboutUpdates (R"({"tag_name":"v99.0.0","html_url":"https://github.com/KallumS/Kalibre-Music-Player/releases/tag/v99.0.0"})");
    snap ("A Newer Version");
    c.newRelease.reset();
    const auto unplugged = music.getSiblingFile ("Unplugged");
    music.moveFileTo (unplugged);
    c.rescan();
    test::waitFor ([&] { return c.libraryCount() == 0 && ! c.scanning(); });
    snap ("A Drive Away");

    // The windows the player opens for work on files, each drawn on its own.
    auto snapWindow = [&] (const juce::String& name, std::function<void()> open)
    {
        open();
        test::waitFor ([] { return false; }, 300);
        auto& desktop = juce::Desktop::getInstance();
        for (int k = desktop.getNumComponents(); --k >= 0;)
            if (auto* w = dynamic_cast<juce::DocumentWindow*> (desktop.getComponent (k)); w && w->isVisible() && w->getContentComponent() != &main)
            {
                auto* content = w->getContentComponent();
                auto img = content->createComponentSnapshot (content->getLocalBounds(), true, 2.0f);
                juce::FileOutputStream os (out.getChildFile (name + ".png"));
                os.setPosition (0);
                os.truncate();
                juce::PNGImageFormat().writeImageToStream (img, os);
                std::printf ("%s\n", out.getChildFile (name + ".png").getFullPathName().toRawUTF8());
                break;
            }
        dialogs::closeAll();
        test::waitFor ([] { return false; }, 100);
    };
    std::vector<std::string> some (c.active().items.begin(), c.active().items.begin() + 3);
    snapWindow ("Tag Editor", [&] { dialogs::tagEditor (main.ctx, some); });
    snapWindow ("Convert", [&] { dialogs::convert (main.ctx, some); });
    snapWindow ("Rename Files", [&] { dialogs::fileOperation (main.ctx, some, dialogs::FileOp::move); });
    snapWindow ("Preferences", [&] { dialogs::preferences (main.ctx, 1); });
    snapWindow ("Preferences Library", [&] { dialogs::preferences (main.ctx, 0); });
    // The drive back, and two of the songs again, from an old player, smaller.
    unplugged.moveFileTo (music);
    for (const int again : { 1, 3 })
    {
        auto f = test::write (juce::String ("Music/Old Player/") + songs[again].title + ".mp3", test::fmt ("mp3"), 44100, 44100 * 3, [] (int ch, int i) { return test::sine (ch, i); });
        juce::String e;
        tagio::write (f.getFullPathName().toStdString(), { { "artist", { songs[again].artist } }, { "title", { songs[again].title } } }, e);
    }
    c.rescan();
    test::waitFor ([&] { return c.library.size() == std::size (songs) + 2 && ! c.scanning(); });
    snapWindow ("Find Duplicates", [&] { dialogs::findDuplicates (main.ctx); });
    snapWindow ("Theme Manager", [&] { dialogs::themeManager (main.ctx); });
    theme::usePalette (14);   // Slate Mint
    snapWindow ("Theme Creator", [&]
    {
        dialogs::themeManager (main.ctx);
        auto& desktop = juce::Desktop::getInstance();
        for (int k = desktop.getNumComponents(); --k >= 0;)
            if (auto* w = dynamic_cast<juce::DocumentWindow*> (desktop.getComponent (k)))
                if (auto* v = dynamic_cast<ThemeManagerView*> (w->getContentComponent())) { v->newTheme(); v->choose (theme::Making::highlight); }
    });
    theme::usePalette (0);
    snapWindow ("Preferences Appearance", [&] { dialogs::preferences (main.ctx, 4); });
    snapWindow ("Add-ons", [&]
    {
        for (auto& f : juce::File (KP_SOURCE_DIR).getChildFile ("Addons").findChildFiles (juce::File::findFiles, false, "*.lua"))
            c.addons->load (f.getFileName().toStdString(), f.loadFileAsString().toStdString());
        dialogs::addons (main.ctx);
    });
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    test::scratch().deleteRecursively();
    return 0;
}
