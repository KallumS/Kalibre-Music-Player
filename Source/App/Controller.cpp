#include "PluginWindows.h"
#include "Controller.h"
#include "KeptFile.h"
#include "Platform.h"
#include "Sources.h"
#include "TagIO.h"
#include "TitleFormat.h"

#include <filesystem>
#include <random>

namespace kp
{

namespace
{
juce::String str (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }
std::string std8 (const juce::String& s) { return s.toStdString(); }
double nowSeconds() { return juce::Time::getMillisecondCounterHiRes() / 1000.0; }
} // namespace

Controller::Controller (const juce::File& settingsFolder, bool withAudio)
    : settings (settingsFolder), plugins (settings.folder())
{
    loadState();

    scanner.onBatch = [this] (LibraryScanner::Batch b)
    {
        for (auto& t : b.found)
        {
            if (! library.isWatched (t.location)) continue;   // its folder was removed while it was read (0034)
            if (t.added == 0) t.added = juce::Time::currentTimeMillis();
            outside.erase (t.location);
            plays.stamp (t);
            library.put (std::move (t));
        }
        // A folder that isn't there keeps its tracks, unseen, until it's back (0024).
        bool changed = false;
        auto& away = library.away;
        for (auto& f : b.here) changed = std::erase (away, f) > 0 || changed;
        juce::StringArray left;
        for (auto& f : b.away)
            if (std::find (away.begin(), away.end(), f) == away.end() && std::find (library.folders.begin(), library.folders.end(), f) != library.folders.end())
            {
                away.push_back (f);
                left.add (str (f));
            }
        if (! left.isEmpty() && ! (messageImportant && messageText.isNotEmpty()))
            say ("Library folder not available: " + left.joinIntoString (", ") + ". Its tracks return when it does.");
        std::erase_if (b.gone, [this] (const std::string& l) { return library.isAway (l); });
        library.remove (b.gone);
        changed = changed || ! left.isEmpty();
        scanStatus = b.status;
        if (changed || ! b.found.empty() || ! b.gone.empty()) { dirty = true; refreshAutoPlaylists(); listeners.call ([] (Listener& l) { l.libraryChanged(); }); }
        if (b.finished)
        {
            scanStatus = {};
            if (addons) addons->fire ("library_changed");
        }
        listeners.call ([] (Listener& l) { l.messageChanged(); });
    };
    watcher.onChange = [this] (const juce::StringArray& folders) { rescan (folders); };

    outputRates = [this]
    {
        std::vector<int> out;
        if (auto* d = devices.getCurrentAudioDevice()) for (double r : d->getAvailableSampleRates()) out.push_back (juce::roundToInt (r));
        return out;
    };
    holdOutput = [this] (bool take)
    {
        if (! take) { hold.release(); return juce::String(); }
        auto* d = devices.getCurrentAudioDevice();
        return d ? hold.take (devices.getAudioDeviceSetup().outputDeviceName) : juce::String ("there isn't one");
    };
    changeOutput = [this] (int rate)
    {
        if (! devices.getCurrentAudioDevice()) return false;
        const auto was = devices.getAudioDeviceSetup();
        auto wanted = was;
        wanted.sampleRate = rate;
        // (Not as a choice of the user's, so it isn't kept as one.)
        const auto error = devices.setAudioDeviceSetup (wanted, false);
        if (auto* d = devices.getCurrentAudioDevice(); d && error.isEmpty() && std::abs (d->getCurrentSampleRate() - rate) < 1.0) return true;
        if (const auto e = devices.setAudioDeviceSetup (was, false); e.isNotEmpty())
            say ("Audio device not started: " + e + " Choose another in Preferences > Playback.", true);
        return false;
    };
    if (withAudio)
    {
        auto saved = settings.getXml ("audio");
        const auto error = devices.initialise (0, 2, saved.get(), true);
        if (error.isNotEmpty()) say ("Audio device not started: " + error + " Choose another in Preferences > Playback.", true);
        devices.addAudioCallback (&player);
        if (auto* d = devices.getCurrentAudioDevice()) outputName = d->getName();
        devices.addChangeListener (this);
    }
    else player.prepareForTest (48000, 512);
    plugins.beforeNewChain = [] { pluginwindows::closeAll(); };   // 0022
    if (! plugins.slots.empty())
        if (auto e = plugins.apply (player); e.isNotEmpty()) say (e, true);

    watchFolders();
    if (withAudio && ! library.folders.empty()) rescan();   // what changed while the player was closed

    addons = std::make_unique<addons::Host> (*this);
    if (withAudio) loadAddons();
    if (loadNote.isNotEmpty()) say (messageImportant && messageText.isNotEmpty() ? loadNote + " " + messageText : loadNote, true);
    offerRates();
    startTimerHz (20);
}

Controller::~Controller()
{
    pluginwindows::closeAll();   // before the plug-ins go with the player (0022)
    quitting = true;
    *alive = false;
    stopTimer();
    if (addons) addons->fire ("shutdown");
    saveAll();
    scanner.cancel();
    jobs.cancelAll();
    devices.removeChangeListener (this);
    devices.removeAudioCallback (&player);
    putRateBack();
    letGo();
    devices.closeAudioDevice();
    addons.reset();
}

//==============================================================================
void Controller::loadState()
{
    // One that's damaged comes back from its last good copy, and it's said (0037).
    juce::StringArray notes { settings.loadNote };
    notes.add (settings.load ("Library.json", [this] (const juce::String& text)
    {
        library = Library();
        int damaged = 0;
        return library.fromJson (std8 (text), &damaged) ? damaged : -1;
    }));
    notes.add (settings.load ("Playlists.json", [this] (const juce::String& text)
    {
        playlists = Playlists();
        int damaged = 0;
        return playlists.fromJson (std8 (text), &damaged) ? damaged : -1;
    }));
    notes.add (settings.load ("Plays.json", [this] (const juce::String& text)
    {
        plays = Plays();
        int damaged = 0;
        return plays.fromJson (std8 (text), &damaged) ? damaged : -1;
    }));
    notes.add (settings.load ("Changes.json", [this] (const juce::String& text)
    {
        changes = Changes();
        int damaged = 0;
        return changes.fromJson (std8 (text), &damaged) ? damaged : -1;
    }));
    for (auto t : std::vector<Track> (library.tracks())) { plays.stamp (t); library.setPlays (t); }
    notes.removeEmptyStrings();
    loadNote = notes.joinIntoString (" ");
    order = (Order) std::clamp (settings.getInt ("order", 0), 0, orderCount - 1);
    player.volumeDb = (float) settings.getDouble ("volume", 0.0);
    replayGain.mode = (rg::Mode) std::clamp (settings.getInt ("rgMode", (int) rg::Mode::track), 0, 3);
    replayGain.preampWith = settings.getDouble ("rgPreampWith", 0);
    replayGain.preampWithout = settings.getDouble ("rgPreampWithout", 0);
    replayGain.preventClipping = settings.getBool ("rgPreventClipping", true);
    replayGain.scanMissing = settings.getBool ("rgScanMissing", true);
    player.crossfadeSeconds = (float) settings.getDouble ("crossfade", 0.0);
    matching = settings.getBool ("matchRates", false);
    alone = OutputHold::available() && settings.getBool ("exclusiveOutput", false);
    player.eq.enabled = settings.getBool ("eqOn", false);
    player.eq.preampDb = (float) settings.getDouble ("eqPreamp", 0.0);
    for (int b = 0; b < Equalizer::bands; ++b) player.eq.gainDb[(size_t) b] = (float) settings.getDouble ("eq" + juce::String (b), 0.0);
    player.eq.changed();
    if (auto chain = settings.getXml ("plugins")) plugins.fromXml (*chain);
    refreshAutoPlaylists();
}

void Controller::saveAll()
{
    bool kept = settings.store ("Library.json", str (library.toJson()));
    kept = settings.store ("Playlists.json", str (playlists.toJson())) && kept;
    kept = savePlays() && kept;
    kept = settings.store ("Changes.json", str (changes.toJson())) && kept;
    changesDirty = false;             // (not kept, everything's tried again: dirty, below)
    settings.set ("order", (int) order);
    settings.set ("volume", (double) player.volumeDb.load());
    settings.set ("rgMode", (int) replayGain.mode);
    settings.set ("rgPreampWith", replayGain.preampWith);
    settings.set ("rgPreampWithout", replayGain.preampWithout);
    settings.set ("rgPreventClipping", replayGain.preventClipping);
    settings.set ("rgScanMissing", replayGain.scanMissing);
    settings.set ("crossfade", (double) player.crossfadeSeconds.load());
    settings.set ("eqOn", player.eq.enabled.load());
    settings.set ("eqPreamp", (double) player.eq.preampDb.load());
    for (int b = 0; b < Equalizer::bands; ++b) settings.set ("eq" + juce::String (b), (double) player.eq.gainDb[(size_t) b].load());
    plugins.capture (player);
    auto chain = plugins.toXml();
    settings.setXml ("plugins", chain.get());
    if (auto audio = devices.createStateXml()) settings.setXml ("audio", audio.get());
    kept = settings.save() && kept;
    // Tried again every minute until it works; said the first time (0025).
    dirty = ! kept;
    if (! kept && ! saveFailed)
        say ("Library and settings not saved. Check the free space and permissions of " + settings.folder().getFullPathName() + ".", true);
    saveFailed = ! kept;
}

bool Controller::savePlays()
{
    playsDirty = ! settings.store ("Plays.json", str (plays.toJson()));
    return ! playsDirty;
}

//==============================================================================
const Track& Controller::track (const std::string& l)
{
    if (auto* t = library.find (l)) return *t;
    auto it = outside.find (l);
    if (it != outside.end()) return it->second;
    Track t;
    juce::String error;
    if (! tagio::read (l, t, error)) t.location = l;
    plays.stamp (t);
    return outside.emplace (l, std::move (t)).first->second;
}

void Controller::forget (const std::string& l) { outside.erase (l); }

std::optional<Track> Controller::nowPlayingTrack() const { return player.isPlaying() ? nowTrack : std::nullopt; }

//==============================================================================
// Playback.

double Controller::gainFor (const Track& t) const
{
    auto v = rg::read (t);
    if (v.empty())
        if (auto it = measuredGain.find (t.location); it != measuredGain.end()) v.trackGain = it->second;
    const bool albums = order == Order::normal || order == Order::repeatPlaylist || order == Order::shuffleAlbums;
    return rg::linearGain (v, replayGain, replayGain.mode == rg::Mode::smart && albums);
}

void Controller::measureLater (const Track& t, std::int64_t)
{
    if (measuring.count (t.location) || measuredGain.count (t.location)) return;
    measuring.insert (t.location);
    auto loc = t.location;
    auto result = std::make_shared<rg::Result>();
    auto ok = std::make_shared<bool> (false);
    jobs.run ("Measuring loudness", 1,
              [loc, result, ok] (int, Job& job) { juce::String e; *ok = measure (loc, *result, e, &job.cancelled); },
              [this, loc, result, ok] (Job&)
              {
                  measuring.erase (loc);
                  if (! *ok || quitting) return;
                  measuredGain[loc] = result->gain;
                  // Every queued play of it learns its gain.
                  for (auto& [token, placed] : tokens)
                      if (placed.location == loc) player.setGain (token, gainFor (track (loc)));
              }, 1);
}

Player::Item Controller::itemFor (const Placed& what)
{
    Player::Item item;
    item.location = what.location;
    item.token = nextToken++;
    tokens[item.token] = what;
    const auto& t = track (what.location);
    item.gain = gainFor (t);
    if (replayGain.mode != rg::Mode::off && replayGain.scanMissing && rg::read (t).empty()) measureLater (t, item.token);
    // Old tokens forgotten (a long session plays many), but never the one heard or the one that
    // asked: a playlist changed often as they play makes many more.
    if (tokens.size() > 64)
        for (auto it = tokens.begin(); it != tokens.end();)
            it = it->first < item.token - 32 && it->first != asking && it->first != player.currentToken() ? tokens.erase (it) : std::next (it);
    return item;
}

std::vector<std::string> Controller::albumKeys (const Playlist& p)
{
    std::vector<std::string> keys;
    keys.reserve (p.items.size());
    for (auto& l : p.items) keys.push_back (tf::format ("%album artist%|%album%|%discnumber%", track (l)));
    return keys;
}

std::optional<Controller::Placed> Controller::after (int p, int i, bool manual, std::int64_t passing)
{
    for (auto& q : upNext)
        if (q.id != passing) return Placed { q.playlist, q.index, q.location, q.id };
    if (p < 0 || p >= (int) playlists.lists.size()) return std::nullopt;
    const auto& list = playlists.lists[(size_t) p];
    const int n = navigator.next (order, i, (int) list.items.size(), order == Order::shuffleAlbums ? albumKeys (list) : std::vector<std::string> {}, manual);
    if (n < 0) return std::nullopt;
    return Placed { p, n, list.items[(size_t) n] };
}

void Controller::prepareNext()
{
    const auto it = tokens.find (asking);
    given = 0;
    if (it == tokens.end() || stopAfterCurrent) { player.setNext (std::nullopt); return; }
    const auto n = after (it->second.playlist, it->second.index, false, it->second.queued);
    if (n) given = n->queued;
    player.setNext (n ? std::optional<Player::Item> (itemFor (*n)) : std::nullopt);
}

void Controller::leaveQueue (std::int64_t id)
{
    if (id == 0 || std::erase_if (upNext, [id] (const Queued& q) { return q.id == id; }) == 0) return;
    listeners.call ([] (Listener& l) { l.playlistsChanged(); });
}

// The next song is read, and in the buffer, up to three quarters of a second before it's heard. If the
// queue no longer starts with it, the one heard is read again from where it is, without it (0039).
bool Controller::takeBack()
{
    const auto it = tokens.find (asking);
    const auto heard = player.currentToken();
    if (it == tokens.end() || it->second.queued == 0 || heard == 0 || heard == asking) return false;
    if (! upNext.empty() && upNext.front().id == it->second.queued) return false;
    asking = heard;
    player.endAfter (heard);
    return true;
}

void Controller::queueChanged()
{
    if (playing())
    {
        const bool back = takeBack();
        const auto it = tokens.find (asking);
        const auto first = after (-1, -1, false, it == tokens.end() ? 0 : it->second.queued);
        if (back || (first ? first->queued : 0) != given) prepareNext();
    }
    listeners.call ([] (Listener& l) { l.playlistsChanged(); });
}

void Controller::setStopAfterCurrent (bool on)
{
    stopAfterCurrent = on;
    if (! playing()) return;
    // What follows is ready from the moment a track starts, so it's taken back, or given again, now (0035).
    const auto heard = player.currentToken();
    if (on) player.endAfter (heard != 0 ? heard : asking);
    else prepareNext();
}

void Controller::begin (const Placed& what)
{
    playlists.playing = what.playlist;
    const auto item = itemFor (what);
    asking = item.token;
    player.play (item);
}

void Controller::playItem (int p, int i)
{
    if (p < 0 || p >= (int) playlists.lists.size()) return;
    const auto& list = playlists.lists[(size_t) p];
    if (i < 0 || i >= (int) list.items.size()) return;
    begin ({ p, i, list.items[(size_t) i] });
}

void Controller::play()
{
    if (playing())
    {
        if (paused()) { player.pause (false); if (addons) addons->fire ("resumed"); listeners.call ([] (Listener& l) { l.playbackChanged(); }); }
        return;
    }
    const int p = playlists.active;
    int i = selected.empty() ? 0 : selected.front();
    if (order == Order::shuffleTracks || order == Order::random || order == Order::shuffleAlbums)
        if (selected.empty()) i = navigator.next (order, -1, (int) active().items.size(), order == Order::shuffleAlbums ? albumKeys (active()) : std::vector<std::string> {});
    playItem (p, i);
}

void Controller::pause()
{
    if (! playing() || paused()) return;
    player.pause (true);
    if (addons) addons->fire ("paused");
    listeners.call ([] (Listener& l) { l.playbackChanged(); });
}

void Controller::playPause()
{
    if (playing() && ! paused()) pause();
    else play();
}

void Controller::stop()
{
    countHeard();
    if (nowTrack && addons) addons->fire ("track_finished", *nowTrack);
    player.stop();
    sinceStop = nextToken;
    stopAfterCurrent = false;
    nowTrack.reset();
    nowIndex = -1;
    if (addons) addons->fire ("stopped");
    listeners.call ([] (Listener& l) { l.playbackChanged(); });
}

void Controller::next()
{
    if (! playing()) { play(); return; }
    if (auto n = after (playlists.playing, nowIndex, true)) begin (*n);
    else stop();
}

void Controller::previous()
{
    if (! playing()) return;
    if (player.position() > 3.0) { seek (0); return; }
    const int p = playlists.playing;
    if (p < 0 || p >= (int) playlists.lists.size()) return;
    const auto& list = playlists.lists[(size_t) p];
    const int prev = navigator.previous (order, nowIndex, (int) list.items.size(), order == Order::shuffleAlbums ? albumKeys (list) : std::vector<std::string> {});
    if (prev >= 0) playItem (p, prev);
}

void Controller::seek (double s)
{
    player.seek (s);
    if (addons) addons->fire ("seeked", s);
}

void Controller::playRandom()
{
    const auto& list = active();
    if (list.items.empty()) return;
    std::uniform_int_distribution<int> pick (0, (int) list.items.size() - 1);
    static std::mt19937 rng { std::random_device {}() };
    playItem (playlists.active, pick (rng));
}

void Controller::setOrder (Order o)
{
    order = o;
    navigator.forget();
    // What follows the track playing changes with it.
    if (playing()) prepareNext();
    dirty = true;
    listeners.call ([] (Listener& l) { l.playbackChanged(); });
}

void Controller::setVolume (double db)
{
    player.volumeDb = (float) std::clamp (db, -60.0, 0.0);
    if (addons) addons->fire ("volume_changed", db);
    dirty = true;
}

void Controller::addToQueue (int p, const std::vector<int>& indices, int at)
{
    const auto* list = playlists.get (p);
    if (! list) return;
    auto place = at < 0 || at > (int) upNext.size() ? upNext.size() : (size_t) at;
    const auto before = nextQueued;
    for (int i : indices)
        if (i >= 0 && i < (int) list->items.size())
            upNext.insert (upNext.begin() + (std::ptrdiff_t) place++, { p, i, list->items[(size_t) i], nextQueued++ });
    if (nextQueued != before) queueChanged();
}

void Controller::moveInQueue (const std::vector<std::int64_t>& ids, int to)
{
    std::deque<Queued> before, moved, rest;
    for (int k = 0; k < (int) upNext.size(); ++k)
    {
        const auto& q = upNext[(size_t) k];
        const bool chosen = std::find (ids.begin(), ids.end(), q.id) != ids.end();
        (chosen ? moved : k < to ? before : rest).push_back (q);
    }
    if (moved.empty()) return;
    before.insert (before.end(), moved.begin(), moved.end());
    before.insert (before.end(), rest.begin(), rest.end());
    upNext = std::move (before);
    queueChanged();
}

void Controller::removeFromQueue (const std::vector<std::int64_t>& ids)
{
    if (std::erase_if (upNext, [&] (const Queued& q) { return std::find (ids.begin(), ids.end(), q.id) != ids.end(); }) > 0) queueChanged();
}

void Controller::clearQueue()
{
    if (upNext.empty()) return;
    upNext.clear();
    queueChanged();
}

void Controller::playQueued (std::int64_t id)
{
    for (auto& q : upNext)
        if (q.id == id) { begin ({ q.playlist, q.index, q.location, q.id }); return; }   // (it leaves the queue once it's heard)
}

void Controller::setReplayGain (const rg::Settings& s)
{
    replayGain = s;
    dirty = true;
    // The track heard takes the new gain at once.
    if (auto token = player.currentToken(); token && nowTrack) player.setGain (token, gainFor (*nowTrack));
}

void Controller::setCrossfade (double seconds)
{
    player.crossfadeSeconds = (float) std::clamp (seconds, 0.0, 20.0);
    dirty = true;
}

void Controller::handle (const Player::Event& e)
{
    using K = Player::Event::Kind;
    switch (e.kind)
    {
        case K::started:
        {
            countHeard();   // the one before, if its last moments made the difference
            if (nowTrack && addons) addons->fire ("track_finished", *nowTrack);
            auto it = tokens.find (e.token);
            if (it != tokens.end())
            {
                playlists.playing = it->second.playlist;
                nowIndex = it->second.index;
                leaveQueue (it->second.queued);   // it's heard: its turn is over
                // Told to follow itself, by a change to the queue made just as it began: what follows is asked again.
                if (it->second.queued != 0 && it->second.queued == given) { asking = e.token; prepareNext(); }
                // The playlist may have changed since: the index follows the location.
                const auto& items = playlists.lists[(size_t) std::clamp (playlists.playing, 0, (int) playlists.lists.size() - 1)].items;
                if (nowIndex < 0 || nowIndex >= (int) items.size() || items[(size_t) nowIndex] != e.location)
                {
                    auto found = std::find (items.begin(), items.end(), e.location);
                    nowIndex = found == items.end() ? -1 : (int) (found - items.begin());
                }
            }
            nowTrack = track (e.location);
            if (e.token != nowToken)
            {
                nowToken = e.token;
                nowSince = juce::Time::currentTimeMillis();
                // From its start, however long ago that was: the window looks only now and then.
                nowFrom = player.secondsHeard() - (player.currentToken() == e.token ? player.position() : 0.0);
                nowLength = nowTrack->length;
                nowCounted = false;
            }
            if (addons) addons->fire ("track_started", *nowTrack);
            listeners.call ([] (Listener& l) { l.playbackChanged(); });
            break;
        }
        case K::wantsNext:
        {
            asking = e.token;
            takeBack();   // the queue may have been changed since it was opened
            prepareNext();
            break;
        }
        case K::ended:
            countHeard();
            stopAfterCurrent = false;
            if (nowTrack && addons) addons->fire ("track_finished", *nowTrack);
            nowTrack.reset();
            nowIndex = -1;
            if (addons) addons->fire ("stopped");
            listeners.call ([] (Listener& l) { l.playbackChanged(); });
            break;
        case K::failed:
            if (auto it = tokens.find (e.token); it != tokens.end()) leaveQueue (it->second.queued);   // it had its turn
            cantPlay (e);
            break;
        case K::cutShort:
            cantPlay (e);
            break;
        case K::wantsRate:
            matchRate (e);
            break;
        case K::cantSeek:
            say ("Can't move to that place in " + str (location::fileName (e.location)) + ". It plays on from where it was.", true);
            listeners.call ([] (Listener& l) { l.playbackChanged(); });
            break;
    }
}

//==============================================================================
// The output at each song's own rate (0042).

namespace
{
juce::String kHz (int rate) { return juce::String (rate / 1000.0, 3).trimCharactersAtEnd ("0").trimCharactersAtEnd (".") + " kHz"; }
}

void Controller::offerRates()
{
    std::vector<int> rates;
    if (matching) rates = outputRates();
    std::erase_if (rates, [this] (int r) { return refused.count (r) > 0; });
    player.setRates (std::move (rates));
}

void Controller::setMatchingRates (bool on)
{
    if (on == matching) return;
    matching = on;
    settings.set ("matchRates", on);
    dirty = true;
    refused.clear();
    offerRates();
    if (! on) putRateBack();
}

void Controller::matchRate (const Player::Event& e)
{
    const int was = juce::roundToInt (player.sampleRate());
    if (matching && e.rate != was)
    {
        if (changeOutput (e.rate))
        {
            if (rateBefore == 0) rateBefore = was;
            rateGiven = e.rate;
        }
        else
        {
            // Not tried again until another output's chosen.
            refused.insert (e.rate);
            offerRates();
            say ("The output can't be changed to " + kHz (e.rate) + ". Songs at that rate are converted.", true);
        }
    }
    player.rateSettled (e.token);
    listeners.call ([] (Listener& l) { l.playbackChanged(); });
}

void Controller::setExclusive (bool on)
{
    if (on == alone) return;
    alone = on;
    settings.set ("exclusiveOutput", on);
    dirty = true;
    holdFailed = false;
    holdError = {};
    keepHold();
}

void Controller::keepHold()
{
    const bool want = alone && playing() && ! paused();
    if (! want)
    {
        letGo();
        holdFailed = false;
        return;
    }
    if (holdingIt || holdFailed) return;
    holdError = holdOutput (true);
    holdingIt = holdError.isEmpty();
    holdFailed = ! holdingIt;
    if (holdFailed) say ("The output isn't kept to the player: " + holdError + ". The music plays all the same.", true);
}

void Controller::letGo()
{
    if (! holdingIt) return;
    holdingIt = false;
    holdOutput (false);
}

void Controller::putRateBack()
{
    if (rateBefore != 0) changeOutput (rateBefore);
    rateBefore = rateGiven = 0;
}

void Controller::changeListenerCallback (juce::ChangeBroadcaster*)
{
    auto* d = devices.getCurrentAudioDevice();
    const auto name = d ? d->getName() : juce::String();
    if (name != outputName)
    {
        outputName = name;
        refused.clear();
        letGo();   // the one it was; the new one's taken at the next tick
        holdFailed = false;
        rateBefore = rateGiven = 0;
    }
    // Changed by the user, here or elsewhere: that's the one it's left at.
    else if (d && rateGiven != 0 && juce::roundToInt (d->getCurrentSampleRate()) != rateGiven) rateBefore = rateGiven = 0;
    offerRates();
}

juce::StringArray Controller::soundChanges() const
{
    juce::StringArray out;
    if (! nowTrack) return out;
    const auto& t = *nowTrack;
    const int rate = juce::roundToInt (player.sampleRate());
    if (t.sampleRate > 0 && t.sampleRate != rate) out.add ("conversion to " + kHz (rate));
    if (t.channels > 0 && t.channels != 2) out.add ("mixing to stereo");
    if (std::abs (gainFor (t) - 1.0) > 1.0e-9) out.add ("ReplayGain");
    const auto& eq = player.eq;
    if (eq.enabled.load() && (eq.preampDb.load() != 0.0f || std::any_of (eq.gainDb.begin(), eq.gainDb.end(), [] (auto& g) { return g.load() != 0.0f; })))
        out.add ("the equaliser");
    if (auto* c = player.chain())
        for (size_t k = 0; k < c->plugins.size(); ++k)
            if (k >= c->bypassed.size() || ! c->bypassed[k]) { out.add ("plug-ins"); break; }
    if (player.muted.load() || player.volumeDb.load() != 0.0f) out.add ("the volume");
    return out;
}

juce::String Controller::soundPath() const
{
    if (! nowTrack) return "Play a song to see here whether its sound is changed on the way out.";
    juce::StringArray song;
    if (! nowTrack->codec.empty()) song.add (str (nowTrack->codec));
    if (nowTrack->bitsPerSample > 0) song.add (juce::String (nowTrack->bitsPerSample) + "-bit");
    if (nowTrack->sampleRate > 0) song.add (kHz (nowTrack->sampleRate));
    const auto by = soundChanges();
    return "Playing: " + song.joinIntoString (", ") + ". Output: " + kHz (juce::roundToInt (player.sampleRate())) + ". "
         + (by.isEmpty() ? juce::String ("The sound isn't changed on the way out.") : "Changed by " + by.joinIntoString (", ") + ".")
         + (holdingIt ? " Kept to this player." : "");
}

//==============================================================================
// Plays (0040).

void Controller::countHeard()
{
    if (! nowTrack || nowCounted) return;
    if (player.currentToken() == nowToken) nowLength = std::max (nowLength, player.length());
    if (player.secondsHeard() - nowFrom < secondsToCount (nowLength)) return;
    nowCounted = true;
    if (! countingPlays()) return;
    const auto location = nowTrack->location;
    plays.add (track (location), nowSince);
    playsHaveChanged ({ location });
}

void Controller::playsHaveChanged (const std::vector<std::string>& locations)
{
    playsDirty = true;
    for (auto& l : locations)
    {
        Track t;
        t.location = l;
        plays.stamp (t);
        library.setPlays (t);
        if (auto it = outside.find (l); it != outside.end()) plays.stamp (it->second);
        if (nowTrack && nowTrack->location == l) plays.stamp (*nowTrack);
    }
    if (! locations.empty()) refreshAutoPlaylists (true);
    listeners.call ([] (Listener& l) { l.playsChanged(); });
}

void Controller::setCountingPlays (bool on)
{
    settings.set ("countPlays", on);
    listeners.call ([] (Listener& l) { l.playsChanged(); });
}

void Controller::clearHistory() { plays.clearHistory(); playsHaveChanged ({}); }
void Controller::removeFromHistory (const std::vector<Plays::Heard>& those) { plays.removeFromHistory (those); playsHaveChanged ({}); }

void Controller::resetPlays (const std::vector<std::string>& locations)
{
    for (auto& l : locations) plays.reset (l);
    playsHaveChanged (locations);
}

// Where a track is in the playlist shown; or it's added to it (an autoplaylist can't be: one called History, then).
std::pair<int, int> Controller::placeOf (const std::string& l)
{
    int p = playlists.active;
    auto find = [this, &l] (int list)
    {
        const auto& items = playlists.lists[(size_t) list].items;
        const auto it = std::find (items.begin(), items.end(), l);
        return it == items.end() ? -1 : (int) (it - items.begin());
    };
    if (const int i = find (p); i >= 0) return { p, i };
    if (playlists.lists[(size_t) p].isAuto())
    {
        p = -1;
        for (size_t k = 0; k < playlists.lists.size() && p < 0; ++k)
            if (playlists.lists[k].name == "History" && ! playlists.lists[k].isAuto()) p = (int) k;
        if (p < 0) { const int shown = playlists.active; p = newPlaylist ("History"); choosePlaylist (shown); }
        if (const int i = find (p); i >= 0) return { p, i };
    }
    addLocations (p, { l });
    return { p, (int) playlists.lists[(size_t) p].items.size() - 1 };
}

void Controller::playAgain (const std::string& l)
{
    const auto [p, i] = placeOf (l);
    playItem (p, i);
}

void Controller::queueAgain (const std::vector<std::string>& locations)
{
    for (auto& l : locations)
    {
        const auto [p, i] = placeOf (l);
        addToQueue (p, i);
    }
}

// The first of several says why: a drive that's gone takes all its tracks, one after another (0038).
void Controller::cantPlay (const Player::Event& e)
{
    if (e.token < sinceStop) return;   // it was still being tried as playing stopped: nobody's waiting for it
    const auto now = nowSeconds();
    if (now - failedAt > 5.0) failures = 0;
    failedAt = now;
    const auto name = str (location::fileName (e.location));
    if (++failures == 1)
        firstFailure = e.kind == Player::Event::Kind::cutShort ? name + " stopped before its end: the rest of it can't be read (check its drive)."
                                                               : "Can't play " + name + ": " + str (e.error) + ".";
    if (failures >= 50)
    {
        // Not round and round a list that repeats, with nothing to be heard.
        const auto many = failures;
        failures = 0;
        stop();
        say (firstFailure + " Stopped after " + juce::String (many) + " tracks in a row that can't be played.", true);
        return;
    }
    say (failures == 1 ? firstFailure : firstFailure + " " + juce::String (failures - 1) + " more can't be played.", true);
}

void Controller::timerCallback()
{
    keepHold();   // (before the output's rate is changed for a song: nobody else can change it then)
    for (auto& e : player.poll()) handle (e);
    countHeard();
    // Kept at once, as the files are changed already; an add-on's many are kept together.
    if (changesDirty) { changesDirty = false; if (! settings.store ("Changes.json", str (changes.toJson()))) dirty = true; }
    // The playlist that was playing takes in what's been played since, now that it isn't.
    if (heldBack >= 0 && (! playing() || (nowTrack && playlists.playing != heldBack))) { heldBack = -1; refreshAutoPlaylists (true); }
    player.takeRetiredChain();   // a chain the audio thread let go of goes here
    tellBrokenPlugins();
    if (++awayCountdown >= 20 * 5) { awayCountdown = 0; lookForAway(); }
    if (addons) addons->tick (nowSeconds() - startedAt);
    if (++saveCountdown >= 20 * 60)
    {
        saveCountdown = 0;
        if (dirty) saveAll();
        else if (playsDirty && ! savePlays()) saveAll();   // (which says it couldn't)
    }
}

void Controller::tellBrokenPlugins()
{
    auto* chain = player.chain();
    if (! chain) return;
    const auto now = chain->broken.load() & ~chain->told;
    if (now == 0) return;
    chain->told |= now;
    juce::StringArray names;
    for (size_t k = 0; k < chain->plugins.size() && k < 64; ++k)
        if ((now >> k) & 1) names.add (chain->plugins[k]->getName());
    say ("Plug-in output not valid: " + names.joinIntoString (", ") + ". Skipped until it recovers.", true);
}

//==============================================================================
// Updates.

void Controller::askAboutUpdates()
{
    if (! settings.getBool ("askAboutUpdates", true)) return;
    juce::Thread::launch ([this, a = alive]
    {
        int status = 0;
        auto stream = juce::URL (updates::address()).createInputStream (
            juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                .withExtraHeaders ("User-Agent: KalibrePlayer/" KP_VERSION "\r\nAccept: application/vnd.github+json")
                .withConnectionTimeoutMs (15000)
                .withStatusCode (&status));
        if (! stream || status != 200) return;
        const auto answer = stream->readEntireStreamAsString();
        juce::MessageManager::callAsync ([this, a, answer] { if (*a) heardAboutUpdates (answer); });
    });
}

void Controller::heardAboutUpdates (const juce::String& answer)
{
    const auto r = updates::read (std8 (answer));
    if (! r || ! updates::newer (r->version, KP_VERSION)) return;
    newRelease = r;
    listeners.call ([] (Listener& l) { l.messageChanged(); });
}

//==============================================================================
// Playlists.

void Controller::notifyPlaylists()
{
    dirty = true;
    listeners.call ([] (Listener& l) { l.playlistsChanged(); });
}

void Controller::choosePlaylist (int i)
{
    if (i < 0 || i >= (int) playlists.lists.size() || i == playlists.active) return;
    playlists.active = i;
    selected.clear();
    notifyPlaylists();
}

int Controller::newPlaylist (const juce::String& name)
{
    const int i = playlists.create (std8 (name));
    playlists.active = i;
    selected.clear();
    notifyPlaylists();
    return i;
}

void Controller::removePlaylist (int i)
{
    if (i == playlists.playing) stop();
    playlists.removeList (i);
    // What was queued from it goes with it; the rest wait on.
    std::erase_if (upNext, [i] (const Queued& q) { return q.playlist == i; });
    if (playing()) takeBack();
    for (auto it = tokens.begin(); it != tokens.end();)
    {
        if (it->second.playlist == i) it = tokens.erase (it);
        else { if (it->second.playlist > i) --it->second.playlist; ++it; }
    }
    for (auto& q : upNext) if (q.playlist > i) --q.playlist;
    if (playing()) prepareNext();
    selected.clear();
    notifyPlaylists();
}

void Controller::renamePlaylist (int i, const juce::String& name)
{
    if (auto* p = playlists.get (i); p && name.trim().isNotEmpty()) { p->name = std8 (name.trim()); notifyPlaylists(); }
}

void Controller::expand (const juce::File& f, std::vector<std::string>& out, int depth)
{
    if (depth > 32) return;
    if (f.isDirectory())
    {
        auto kids = f.findChildFiles (juce::File::findFilesAndDirectories, false);
        std::sort (kids.begin(), kids.end(), [] (const juce::File& a, const juce::File& b)
                   { return naturalCompare (a.getFileName().toStdString(), b.getFileName().toStdString()) < 0; });
        for (auto& k : kids) if (! k.getFileName().startsWithChar ('.')) expand (k, out, depth + 1);
        return;
    }
    const auto ext = f.getFileExtension().fromFirstOccurrenceOf (".", false, false).toLowerCase().toStdString();
    const auto path = f.getFullPathName().toStdString();
    if (ext == "m3u" || ext == "m3u8") { for (auto& l : readM3u (std8 (f.loadFileAsString()), std8 (f.getParentDirectory().getFullPathName()))) out.push_back (l); return; }
    if (ext == "pls") { for (auto& l : readPls (std8 (f.loadFileAsString()), std8 (f.getParentDirectory().getFullPathName()))) out.push_back (l); return; }
    if (isArchiveExtension (ext))
    {
        juce::String error;
        auto entries = sources::list (f, error);
        std::sort (entries.begin(), entries.end(), [] (auto& a, auto& b) { return naturalCompare (a.path, b.path) < 0; });
        for (auto& e : entries) out.push_back (location::archive (path, e.path));
        return;
    }
    if (isAudioExtension (ext)) out.push_back (path);
}

int Controller::addFiles (int p, const juce::Array<juce::File>& files, int at)
{
    std::vector<std::string> locs;
    for (auto& f : files) expand (f, locs);
    addLocations (p, locs, at);
    return (int) locs.size();
}

void Controller::addLocations (int p, const std::vector<std::string>& locs, int at)
{
    auto* list = playlists.get (p);
    if (! list || locs.empty()) return;
    Playlists::insertItems (*list, at, locs);
    // Tags of files outside the library read now, in the background.
    std::vector<std::string> unread;
    for (auto& l : locs) if (! library.find (l) && ! outside.count (l)) unread.push_back (l);
    if (! unread.empty())
    {
        for (auto& l : unread) { Track t; t.location = l; plays.stamp (t); outside[l] = t; }
        auto results = std::make_shared<std::vector<Track>> (unread.size());
        jobs.run ("Reading tags", (int) unread.size(),
                  [unread, results] (int i, Job&) { juce::String e; tagio::read (unread[(size_t) i], (*results)[(size_t) i], e); (*results)[(size_t) i].location = unread[(size_t) i]; },
                  [this, unread, results] (Job&)
                  {
                      if (quitting) return;
                      for (auto& t : *results) { plays.stamp (t); outside[t.location] = t; }
                      // One played before its tags were read has them now, and its gain.
                      for (auto& [token, placed] : tokens)
                          if (std::find (unread.begin(), unread.end(), placed.location) != unread.end()) player.setGain (token, gainFor (track (placed.location)));
                      if (nowTrack && std::find (unread.begin(), unread.end(), nowTrack->location) != unread.end())
                      {
                          nowTrack = track (nowTrack->location);
                          listeners.call ([] (Listener& l) { l.playbackChanged(); });
                      }
                      listeners.call ([] (Listener& l) { l.playlistsChanged(); });
                  });
    }
    playlistEdited (p);
}

void Controller::playlistEdited (int p)
{
    // What plays and what's queued follow their tracks to their new places.
    auto* list = playlists.get (p);
    if (! list) return;
    auto reindex = [&] (int& index, const std::string& loc)
    {
        if (index >= 0 && index < (int) list->items.size() && list->items[(size_t) index] == loc) return;
        auto found = std::find (list->items.begin(), list->items.end(), loc);
        index = found == list->items.end() ? -1 : (int) (found - list->items.begin());
    };
    for (auto& [token, placed] : tokens) if (placed.playlist == p) reindex (placed.index, placed.location);
    for (auto& q : upNext) if (q.playlist == p) reindex (q.index, q.location);
    if (p == playlists.playing && nowTrack) reindex (nowIndex, nowTrack->location);
    // Another list's change doesn't touch what's been heard of the one playing: shuffled, its songs would come again too soon (0040).
    if (p == playlists.playing || ! playing()) navigator.forget();
    if (playing()) prepareNext();   // what follows is as the list is now (0035)
    notifyPlaylists();
}

void Controller::removeItems (int p, const std::vector<int>& indices)
{
    if (auto* list = playlists.get (p)) { Playlists::removeItems (*list, indices); if (p == playlists.active) selected.clear(); playlistEdited (p); }
}

void Controller::moveItems (int p, const std::vector<int>& indices, int to)
{
    if (auto* list = playlists.get (p))
    {
        auto now = Playlists::moveItems (*list, indices, to);
        if (p == playlists.active) selected = now;
        playlistEdited (p);
    }
}

void Controller::sortPlaylist (int p, const std::string& pattern, bool descending)
{
    auto* list = playlists.get (p);
    if (! list) return;
    std::vector<const Track*> ts;
    for (auto& l : list->items) ts.push_back (&track (l));
    sortByPattern (ts, pattern, descending);
    for (size_t k = 0; k < ts.size(); ++k) list->items[k] = ts[k]->location;
    playlistEdited (p);
}

void Controller::shufflePlaylist (int p)
{
    if (auto* list = playlists.get (p))
    {
        static std::mt19937 rng { std::random_device {}() };
        std::shuffle (list->items.begin(), list->items.end(), rng);
        playlistEdited (p);
    }
}

void Controller::clearPlaylist (int p)
{
    if (auto* list = playlists.get (p)) { list->items.clear(); playlistEdited (p); }
}

int Controller::newAutoPlaylist (const juce::String& name, const std::string& query)
{
    const int p = newPlaylist (name);
    playlists.lists[(size_t) p].query = query;
    refreshAutoPlaylists();
    return p;
}

void Controller::refreshAutoPlaylists (bool byPlays)
{
    for (size_t k = 0; k < playlists.lists.size(); ++k)
    {
        auto& p = playlists.lists[k];
        if (! p.isAuto()) continue;
        if (byPlays)
        {
            const auto q = lower (p.query);
            if (q.find ("play_count") == std::string::npos && q.find ("_played") == std::string::npos) continue;
            // One in order of when it was played would put each song first as it's heard, and go round the same two for ever.
            if (nowTrack && (int) k == playlists.playing) { heldBack = (int) k; continue; }
        }
        std::vector<std::string> items;
        for (auto i : library.search (Query (p.query))) items.push_back (library.tracks()[i].location);
        if (items == p.items) continue;
        // What's chosen stays the same tracks, wherever they are now.
        std::vector<std::string> were;
        if ((int) k == playlists.active)
            for (int i : selected) if (i >= 0 && i < (int) p.items.size()) were.push_back (p.items[(size_t) i]);
        p.items = std::move (items);
        if ((int) k == playlists.active)
        {
            selected.clear();
            for (auto& l : were)
                if (auto it = std::find (p.items.begin(), p.items.end(), l); it != p.items.end()) selected.push_back ((int) (it - p.items.begin()));
            std::sort (selected.begin(), selected.end());
        }
        playlistEdited ((int) k);
    }
}

int Controller::librarySelectionPlaylist()
{
    for (size_t k = 0; k < playlists.lists.size(); ++k)
        if (playlists.lists[k].name == "Library Selection") return (int) k;
    const int i = playlists.create ("Library Selection");
    notifyPlaylists();
    return i;
}

bool Controller::exportPlaylist (int p, const juce::File& f)
{
    auto* list = playlists.get (p);
    if (! list) return false;
    std::vector<std::string> titles;
    std::vector<double> lengths;
    for (auto& l : list->items) { auto& t = track (l); titles.push_back (tf::format ("[%artist% - ]%title%", t)); lengths.push_back (t.length); }
    return replaceText (f, str (writeM3u (list->items, titles, lengths)));
}

bool Controller::importPlaylist (const juce::File& f)
{
    const int p = newPlaylist (f.getFileNameWithoutExtension());
    return addFiles (p, { f }) > 0;
}

void Controller::setSelection (std::vector<int> s)
{
    selected = std::move (s);
    if (addons) addons->fire ("selection_changed");
    listeners.call ([] (Listener& l) { l.selectionChanged(); });
}

std::vector<std::string> Controller::selectedLocations()
{
    std::vector<std::string> out;
    const auto& items = active().items;
    for (int i : selected) if (i >= 0 && i < (int) items.size()) out.push_back (items[(size_t) i]);
    return out;
}

//==============================================================================
// The library.

void Controller::watchFolders()
{
    juce::StringArray all;
    for (auto& x : library.folders) all.add (str (x));
    watcher.watch (all);
}

// Folders that were away, looked at now and then on a thread of its own (a sleeping drive
// or a server can take seconds to say); one that's back is watched and looked through.
void Controller::lookForAway()
{
    if (library.away.empty() || scanner.busy() || askingAway->exchange (true)) return;
    const bool started = juce::Thread::launch ([this, a = alive, asking = askingAway, folders = library.away]
    {
        juce::StringArray back;
        for (auto& f : folders) if (! LibraryScanner::isAway (str (f))) back.add (str (f));
        *asking = false;
        if (back.isEmpty()) return;
        juce::MessageManager::callAsync ([this, a, back]
        {
            if (! *a || scanner.busy()) return;   // a scan going: found again a moment later
            watchFolders();
            rescan (back);
        });
    });
    if (! started) *askingAway = false;
}

void Controller::addFolder (const juce::File& f)
{
    const auto path = std8 (f.getFullPathName());
    if (std::find (library.folders.begin(), library.folders.end(), path) != library.folders.end()) { rescan ({ f.getFullPathName() }); return; }
    library.folders.push_back (path);
    watchFolders();
    dirty = true;
    rescan ({ f.getFullPathName() });
    listeners.call ([] (Listener& l) { l.libraryChanged(); });
}

void Controller::removeFolder (const juce::String& folder)
{
    auto& fs = library.folders;
    fs.erase (std::remove (fs.begin(), fs.end(), std8 (folder)), fs.end());
    std::erase (library.away, std8 (folder));
    library.removeUnder (std8 (folder));
    watchFolders();
    dirty = true;
    refreshAutoPlaylists();
    listeners.call ([] (Listener& l) { l.libraryChanged(); });
}

void Controller::rescan (const juce::StringArray& foldersIn)
{
    juce::StringArray folders = foldersIn;
    if (folders.isEmpty()) for (auto& f : library.folders) folders.add (str (f));
    if (folders.isEmpty()) return;
    // A scan already going is stopped, and what it had left is looked through with these (0034).
    for (auto& f : scanner.stop())
        if (std::find (library.folders.begin(), library.folders.end(), std8 (f)) != library.folders.end()) folders.addIfNotAlreadyThere (f);
    std::unordered_map<std::string, LibraryScanner::Known> known;
    for (auto& t : library.tracks()) known[t.location] = { t.modified, t.fileSize };
    scanStatus = juce::String::fromUTF8 ("Scanning the library\xe2\x80\xa6");
    scanner.scan (folders, std::move (known));
    listeners.call ([] (Listener& l) { l.messageChanged(); });
}

void Controller::tracksChanged (const std::vector<std::string>& locs)
{
    for (auto& l : locs)
    {
        Track t;
        juce::String error;
        if (! tagio::read (l, t, error)) continue;
        plays.stamp (t);
        if (auto* old = library.find (l)) { t.added = old->added; library.put (std::move (t)); }
        else outside[l] = std::move (t);
        if (nowTrack && nowTrack->location == l) nowTrack = track (l);
        measuredGain.erase (l);
    }
    dirty = true;
    refreshAutoPlaylists();
    listeners.call ([] (Listener& l) { l.libraryChanged(); });
    listeners.call ([] (Listener& l) { l.playlistsChanged(); });
}

void Controller::fileMoved (const std::string& from, const std::string& to)
{
    library.move (from, to);
    plays.move (from, to);
    changes.follow (from, to);
    playsDirty = true;
    if (auto it = outside.find (from); it != outside.end()) { auto t = it->second; t.location = to; outside.erase (it); outside[to] = t; }
    for (auto& p : playlists.lists) for (auto& i : p.items) if (i == from) i = to;
    for (auto& [token, placed] : tokens) if (placed.location == from) placed.location = to;
    for (auto& q : upNext) if (q.location == from) q.location = to;
    if (nowTrack && nowTrack->location == from) nowTrack->location = to;
    dirty = true;
}

//==============================================================================
void Controller::say (const juce::String& m, bool important)
{
    messageText = m;
    messageImportant = important;
    listeners.call ([] (Listener& l) { l.messageChanged(); });
}

std::vector<Track> Controller::query (const std::string& q)
{
    std::vector<Track> out;
    for (auto i : library.search (Query (q)))
    {
        out.push_back (library.tracks()[i]);
        if (out.size() >= 10000) break;
    }
    return out;
}

std::vector<std::string> Controller::playlistNames()
{
    std::vector<std::string> out;
    for (auto& p : playlists.lists) out.push_back (p.name);
    return out;
}

std::vector<Track> Controller::playlistItems (int i)
{
    std::vector<Track> out;
    if (auto* p = playlists.get (i)) for (auto& l : p->items) out.push_back (track (l));
    return out;
}

void Controller::queue (const std::string& l)
{
    auto& items = active().items;
    auto found = std::find (items.begin(), items.end(), l);
    int index;
    if (found == items.end()) { addLocations (playlists.active, { l }); index = (int) active().items.size() - 1; }
    else index = (int) (found - items.begin());
    addToQueue (playlists.active, index);
}

std::vector<Track> Controller::selection()
{
    std::vector<Track> out;
    for (auto& l : selectedLocations()) out.push_back (track (l));
    return out;
}

//==============================================================================
// Changes to the files, undone and redone (0041).

namespace
{
constexpr juce::int64 aWhile = 10 * 60 * 1000, justNow = 2000;
}

void Controller::changesHaveChanged()
{
    stuck = 0;
    changesDirty = true;
    listeners.call ([] (Listener& l) { l.changesChanged(); });
}

tagio::Report Controller::changeTags (const juce::String& title, const std::vector<std::pair<std::string, Tags>>& wanted, bool join)
{
    tagio::Report report;
    std::vector<std::string> written;
    std::vector<Tags> were;
    for (auto& [l, tags] : wanted)
    {
        // What it was is read from the file: another program may have changed it since the library did.
        Track was;
        juce::String error;
        const bool known = tagio::read (l, was, error);
        if (! report.write (l, tags)) continue;
        written.push_back (l);
        were.push_back (known ? was.tags : track (l).tags);
    }
    if (written.empty()) return report;
    tracksChanged (written);
    ChangeStep step { std8 (title), juce::Time::currentTimeMillis(), {}, {} };
    for (size_t k = 0; k < written.size(); ++k)
        if (auto c = tagChange (written[k], were[k], track (written[k]).tags); ! c.before.empty() || ! c.after.empty()) step.tags.push_back (std::move (c));
    if (step.size() == 0) return report;
    const bool joined = join && ! changes.undo.empty() && step.when - changes.undo.back().when < justNow;
    changes.add (std::move (step), joined);
    changesHaveChanged();
    return report;
}

// What's playing can't move to another folder under the decoder: it's stopped first if it's among them.
void Controller::makeWay (const std::vector<FileMove>& moves)
{
    if (! nowTrack) return;
    for (auto& m : moves)
        if (m.from == nowTrack->location && location::directory (m.from) != location::directory (m.to)) { stop(); return; }
}

int Controller::moveFiles (const juce::String& title, const std::vector<FileMove>& moves, juce::StringArray& failed)
{
    makeWay (moves);
    int done = 0;
    ChangeStep step { std8 (title), juce::Time::currentTimeMillis(), {}, {} };
    for (auto& m : moves)
    {
        const juce::File from (str (m.from)), to (str (m.to));
        juce::String error;
        if (! moveFile (from, to, false, error)) { failed.add (from.getFileName() + ": " + error); continue; }
        ++done;
        if (m.from == m.to) continue;
        fileMoved (m.from, m.to);
        step.moves.push_back (m);
    }
    if (step.size() > 0)
    {
        changes.add (std::move (step));
        changesHaveChanged();
        listeners.call ([] (Listener& l) { l.libraryChanged(); });
    }
    playlistEdited (playlists.active);
    return done;
}

int Controller::trashCopies (const std::vector<Copy>& those)
{
    const juce::String bin (platform::words().trash);
    int done = 0;
    juce::StringArray failed;
    std::vector<std::string> gone, kept;
    for (auto& copy : those)
    {
        const auto name = str (location::fileName (copy.location));
        const juce::File f (str (copy.location));
        auto no = [&] (const juce::String& why) { failed.add (name + ": " + why); };
        if (location::isArchive (copy.location)) { no ("files in archives are read-only"); continue; }
        if (! f.existsAsFile()) { no ("file not found"); continue; }
        if (f.getSize() != copy.size || f.getLastModificationTime().toMilliseconds() != copy.modified) { no ("it's been changed since"); continue; }
        if (! copy.kept.empty())
        {
            const auto other = sources::fileOf (copy.kept);
            if (! other.existsAsFile()) { no ("the copy to be kept isn't there"); continue; }
            // Two ways to one file (a link, a folder that's in the library twice) aren't two copies.
            std::error_code e;
            auto path = [] (const juce::File& x) { return std::filesystem::path (reinterpret_cast<const char8_t*> (x.getFullPathName().toRawUTF8())); };
            if (std::filesystem::equivalent (path (f), path (other), e) || e) { no ("it's the same file as the one kept"); continue; }
        }
        if (nowTrack && nowTrack->location == copy.location) stop();
        if (! moveToTrash (f)) { no ("it can't be moved to " + bin); continue; }
        ++done;
        gone.push_back (copy.location);
        if (copy.kept.empty()) continue;
        for (auto& p : playlists.lists) for (auto& i : p.items) if (i == copy.location) i = copy.kept;
        for (auto& [token, placed] : tokens) if (placed.location == copy.location) placed.location = copy.kept;
        for (auto& q : upNext) if (q.location == copy.location) q.location = copy.kept;
        plays.merge (copy.location, copy.kept);
        kept.push_back (copy.kept);
    }
    if (done > 0)
    {
        library.remove (gone);
        for (auto& l : gone) outside.erase (l);
        dirty = true;
        refreshAutoPlaylists();
        playsHaveChanged (kept);
        for (int p = 0; p < (int) playlists.lists.size(); ++p) playlistEdited (p);
        listeners.call ([] (Listener& l) { l.libraryChanged(); });
        listeners.call ([] (Listener& l) { l.playlistsChanged(); });
    }
    auto m = juce::String (done) + (done == 1 ? " file" : " files") + " moved to " + bin + ".";
    if (! failed.isEmpty()) m << " Not moved: " << tagio::few (failed) << ".";
    say (m, ! failed.isEmpty());
    return done;
}

juce::String Controller::nextChange (bool undoing) const
{
    const auto& list = undoing ? changes.undo : changes.redo;
    if (list.empty()) return {};
    const auto n = (int) list.back().size();
    return str (list.back().title) + " (" + juce::String (n) + (n == 1 ? " File)" : " Files)");
}

bool Controller::isOld (bool undoing) const
{
    const auto& list = undoing ? changes.undo : changes.redo;
    return ! list.empty() && juce::Time::currentTimeMillis() - list.back().when > aWhile;
}

void Controller::change (bool undoing)
{
    auto& from = undoing ? changes.undo : changes.redo;
    if (from.empty()) return;
    auto step = from.back();
    from.pop_back();
    ChangeStep did { step.title, juce::Time::currentTimeMillis(), {}, {} }, left { step.title, step.when, {}, {} };
    juce::StringArray failed, since;

    if (! step.moves.empty())
    {
        auto moves = step.moves;
        if (undoing)
        {
            // Back the way they came, the last first: a name one took may have been another's.
            std::reverse (moves.begin(), moves.end());
            for (auto& m : moves) std::swap (m.from, m.to);
        }
        makeWay (moves);
        for (auto& m : moves)
        {
            const juce::File here (str (m.from)), there (str (m.to));
            juce::String error;
            const bool moved = moveFile (here, there, false, error);
            if (moved) fileMoved (m.from, m.to);
            else failed.add (here.getFileName() + ": " + error);
            (moved ? did : left).moves.push_back (undoing ? FileMove { m.to, m.from } : m);
        }
        if (undoing) for (auto* s : { &did, &left }) std::reverse (s->moves.begin(), s->moves.end());
    }

    std::vector<std::string> written;
    for (auto& c : step.tags)
    {
        const auto name = str (location::fileName (c.location));
        Track now;
        juce::String error;
        if (! tagio::read (c.location, now, error)) { failed.add (name + ": " + error); left.tags.push_back (c); continue; }
        auto tags = now.tags;
        auto mine = c;
        const auto others = applyChange (mine, tags, undoing);
        if (tags != now.tags && ! tagio::write (c.location, tags, error)) { failed.add (name + ": " + error); left.tags.push_back (c); continue; }
        written.push_back (c.location);
        juce::StringArray fields;
        for (auto& f : others) fields.add (str (f).toUpperCase());
        if (! fields.isEmpty()) since.add (name + ": " + fields.joinIntoString (", "));
        if (! mine.before.empty() || ! mine.after.empty()) did.tags.push_back (std::move (mine));
    }
    if (! written.empty()) tracksChanged (written);

    // What couldn't be, a drive that's away perhaps, waits to be tried again; if none of it can be a
    // second time, it's let go, so it doesn't stand in the way of the one before.
    const bool nothing = written.empty() && did.size() == 0;
    const bool letGo = nothing && stuck > 0;
    const int tries = nothing && ! letGo ? stuck + 1 : 0;
    const auto count = (int) did.size();   // not those whose every field was changed since
    if (left.size() > 0 && ! letGo) from.push_back (std::move (left));
    if (did.size() > 0) (undoing ? changes.redo : changes.undo).push_back (std::move (did));
    changesHaveChanged();
    stuck = tries;
    listeners.call ([] (Listener& l) { l.libraryChanged(); });
    playlistEdited (playlists.active);

    const juce::String word (undoing ? "undone" : "redone");
    juce::String m = nothing    ? str (step.title) + " not " + word + ": " + tagio::few (failed) + "."
                   : count == 0 ? str (step.title) + " not " + word + "."
                                : str (step.title) + " " + word + " in " + juce::String (count) + (count == 1 ? " file." : " files.");
    if (! nothing && ! failed.isEmpty()) m << " Not " << word << ": " << tagio::few (failed) << ".";
    if (letGo) m << " It's been passed over.";
    else if (! failed.isEmpty()) m << " Put that right and choose " << (undoing ? "Undo" : "Redo") << " again.";
    if (! since.isEmpty()) m << " Changed since, so left as they are: " << tagio::few (since) << ".";
    say (m, ! failed.isEmpty() || ! since.isEmpty());
}

//==============================================================================
std::optional<Track> Controller::readTrack (const std::string& l)
{
    const auto& t = track (l);
    if (t.length <= 0 && t.tags.empty() && ! sources::fileOf (l).existsAsFile()) return std::nullopt;
    return t;
}

bool Controller::writeTags (const std::string& l, const Tags& wanted)
{
    Tags tags = track (l).tags;
    for (auto& [k, v] : wanted)
    {
        if (v.empty()) tags.erase (k);
        else tags[k] = v;
    }
    const auto report = changeTags ("Add-on's Tag Changes", { { l, tags } }, true);
    if (report.troubled()) say (report.message ("Tags written to"), true);
    return report.written > 0;
}

void Controller::print (const std::string& addon, const std::string& text)
{
    addonConsole.add (str ("[" + addon + "] " + text));
    while (addonConsole.size() > 500) addonConsole.remove (0);
    listeners.call ([] (Listener& l) { l.messageChanged(); });
}

std::string Controller::settingsGet (const std::string& addon, const std::string& key)
{
    return std8 (settings.get (str ("addon." + addon + "." + key)));
}

void Controller::settingsSet (const std::string& addon, const std::string& key, const std::string& value)
{
    settings.set (str ("addon." + addon + "." + key), str (value));
}

void Controller::loadAddons()
{
    addons->unloadAll();
    const auto dir = settings.addonsFolder();
    dir.createDirectory();
    for (auto& f : dir.findChildFiles (juce::File::findFilesAndDirectories, false))
    {
        juce::File code;
        if (f.hasFileExtension ("lua")) code = f;
        else if (f.isDirectory() && f.getChildFile ("main.lua").existsAsFile()) code = f.getChildFile ("main.lua");
        else continue;
        const auto id = std8 (f.getFileName());
        if (auto* info = addons->info (id)) info->enabled = settings.getBool ("addon." + f.getFileName() + ".enabled", true);
        else if (! settings.getBool ("addon." + f.getFileName() + ".enabled", true))
        {
            // Known but turned off: listed, not run.
            addons->load (id, "");
            addons->info (id)->enabled = false;
            addons->unload (id);
            continue;
        }
        addons->load (id, std8 (code.loadFileAsString()));
    }
    if (addons) addons->fire ("startup");
    listeners.call ([] (Listener& l) { l.messageChanged(); });
}

juce::String Controller::importAddon (const juce::File& f)
{
    const auto dir = settings.addonsFolder();
    dir.createDirectory();
    if (f.hasFileExtension ("lua"))
    {
        if (! f.copyFileTo (dir.getChildFile (f.getFileName()))) return "it can't be copied";
    }
    else if (f.isDirectory())
    {
        if (! f.getChildFile ("main.lua").existsAsFile()) return "no main.lua in the folder";
        if (! f.copyDirectoryTo (dir.getChildFile (f.getFileName()))) return "it can't be copied";
    }
    else if (f.hasFileExtension ("zip"))
    {
        // Opened beside the one installed, which stays until the new one is known to be good.
        const auto opened = dir.getChildFile (".import-" + juce::String (juce::Random::getSystemRandom().nextInt (0x7fffffff)));
        const auto giveUp = [&opened] (const char* why) { opened.deleteRecursively(); return juce::String (why); };
        juce::ZipFile zip (f);
        if (zip.getNumEntries() == 0 || zip.uncompressTo (opened).failed()) return giveUp ("the .zip can't be opened");
        // A zip of a folder: that folder's main.lua.
        auto fresh = opened;
        if (! fresh.getChildFile ("main.lua").existsAsFile())
        {
            const auto inner = opened.findChildFiles (juce::File::findDirectories, false);
            if (inner.size() != 1 || ! inner[0].getChildFile ("main.lua").existsAsFile()) return giveUp ("no main.lua in the .zip");
            fresh = inner[0];
        }
        const auto target = dir.getChildFile (f.getFileNameWithoutExtension());
        const auto old = opened.getSiblingFile (opened.getFileName() + "-old");
        if (target.exists() && ! target.moveFileTo (old)) return giveUp ("the installed one is in use");
        if (! fresh.moveFileTo (target))
        {
            old.moveFileTo (target);
            return giveUp ("it can't be copied");
        }
        old.deleteRecursively();
        opened.deleteRecursively();
    }
    else return "not a .lua file, a folder with a main.lua, or a .zip of one";
    loadAddons();
    return {};
}

} // namespace kp
