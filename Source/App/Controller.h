/*
    Controller - the player as a whole, on the window's thread: the library,
    the playlists, what plays and what's next, the plug-ins, the jobs and the
    add-ons. Every view asks it, and listens to it for changes.

    It's also what add-ons reach (addons::Api).
*/

#pragma once

#include "Addons.h"
#include "Changes.h"
#include "FolderWatcher.h"
#include "Jobs.h"
#include "Library.h"
#include "LibraryScanner.h"
#include "Player.h"
#include "Playlists.h"
#include "Plays.h"
#include "Plugins.h"
#include "ReplayGain.h"
#include "OutputHold.h"
#include "Settings.h"
#include "TagIO.h"
#include "Trash.h"
#include "Updates.h"

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <deque>
#include <set>

namespace kp
{

class Controller : public addons::Api, private juce::Timer, private juce::ChangeListener
{
public:
    // `settingsFolder` empty: the usual place. `withAudio`: open the audio device (not in tests).
    explicit Controller (const juce::File& settingsFolder = {}, bool withAudio = true);
    ~Controller() override;

    Settings settings;
    Library library;
    Playlists playlists;
    Plays plays;                 // what's been listened to; changed through the functions below (0040)
    Player player;
    Plugins plugins;
    Jobs jobs;
    juce::AudioDeviceManager devices;
    std::unique_ptr<addons::Host> addons;

    //==========================================================================
    struct Listener
    {
        virtual ~Listener() = default;
        virtual void libraryChanged() {}
        virtual void playlistsChanged() {}       // lists added, removed, renamed, chosen, their items changed
        virtual void playbackChanged() {}        // a track started, paused, stopped
        virtual void selectionChanged() {}
        virtual void messageChanged() {}
        virtual void changesChanged() {}         // there's something else to undo or redo
        virtual void playsChanged() {}           // a song counted as played, or the history changed
    };
    void addListener (Listener* l) { listeners.add (l); }
    void removeListener (Listener* l) { listeners.remove (l); }

    //==========================================================================
    // Tracks: the library's, or read once for files outside it.
    const Track& track (const std::string& location);
    void forget (const std::string& location);     // read it again next time

    //==========================================================================
    // Playback.
    void playItem (int playlist, int index);
    void playPause();
    void play();
    void pause();
    void stop();
    void next();
    void previous();
    void seek (double seconds);
    void playRandom();
    bool playing() const { return player.isPlaying(); }
    bool paused() const { return player.isPaused(); }
    std::optional<Track> nowPlayingTrack() const;
    int playingPlaylist() const { return playlists.playing; }
    int playingIndex() const { return nowIndex; }
    Order order = Order::normal;
    void setOrder (Order);
    // Stops once the track heard is over, then is off again (0035).
    bool stopAfterCurrent = false;
    void setStopAfterCurrent (bool);
    void setVolume (double db);
    double volume() const { return player.volumeDb.load(); }
    // Queue: tracks to play next, before the playlist's own order. Each stays here until it's
    // heard, or can't be; the player is only ever told of the first (0035).
    struct Queued
    {
        int playlist, index;        // where it is now; the index is -1 once it's taken out of its playlist
        std::string location;
        std::int64_t id;            // the queue's own name for it: the same track can be in it twice
    };
    std::deque<Queued> upNext;
    void addToQueue (int playlist, int index) { addToQueue (playlist, std::vector<int> { index }); }
    void addToQueue (int playlist, const std::vector<int>& indices, int at = -1);   // at -1: the end
    // The queue put in another order, or some of it taken out, by its own names (0039).
    void moveInQueue (const std::vector<std::int64_t>& ids, int to);                // before the one now at `to`
    void removeFromQueue (const std::vector<std::int64_t>& ids);
    void clearQueue();
    void playQueued (std::int64_t id);                                              // now; the rest wait on

    // Play counts and the history (0040). A song counts once enough of it has been heard.
    bool countingPlays() const { return settings.getBool ("countPlays", true); }
    void setCountingPlays (bool);
    void clearHistory();
    void removeFromHistory (const std::vector<Plays::Heard>&);
    void resetPlays (const std::vector<std::string>& locations);
    void playAgain (const std::string& location);                       // where it is in the playlist shown, or added
    void queueAgain (const std::vector<std::string>& locations);

    rg::Settings replayGain;
    void setReplayGain (const rg::Settings&);
    void setCrossfade (double seconds);
    // The output's rate changed to each song's own (0042). It's the whole computer's, so it's put back after.
    void setMatchingRates (bool);
    bool matchingRates() const { return matching; }
    juce::String soundPath() const;           // what the song playing is, what the output's at, and what changes it between
    juce::StringArray soundChanges() const;   // empty: it goes out exactly as it is in the file
    std::function<std::vector<int>()> outputRates;   // the output's; the tests have their own
    std::function<bool (int)> changeOutput;
    // The output kept to this player while it plays; let go of as it's paused or stopped (0043). On a Mac.
    void setExclusive (bool);
    bool exclusive() const { return alone; }
    bool holdingOutput() const { return holdingIt; }
    std::function<juce::String (bool)> holdOutput;   // true: takes it ("" or why it can't be); false: lets go. The tests have their own

    //==========================================================================
    // Playlists.
    Playlist& active() { return playlists.lists[(size_t) playlists.active]; }
    void choosePlaylist (int);
    int newPlaylist (const juce::String& name = {});
    void removePlaylist (int);
    void renamePlaylist (int, const juce::String&);
    // Files, folders, archives and playlist files added (at -1: the end). Returns how many tracks.
    int addFiles (int playlist, const juce::Array<juce::File>&, int at = -1);
    void addLocations (int playlist, const std::vector<std::string>&, int at = -1);
    void removeItems (int playlist, const std::vector<int>&);
    void moveItems (int playlist, const std::vector<int>&, int to);
    void sortPlaylist (int playlist, const std::string& pattern, bool descending);
    void shufflePlaylist (int playlist);
    void playlistEdited (int playlist);          // after any change to its items
    // `byPlays`: only those that ask about plays, and not the one playing: its order isn't changed by its own songs (0040).
    void refreshAutoPlaylists (bool byPlays = false);
    int newAutoPlaylist (const juce::String& name, const std::string& query);
    // "Library Selection": what the library browser shows, as foobar's.
    int librarySelectionPlaylist();
    bool exportPlaylist (int playlist, const juce::File&);
    bool importPlaylist (const juce::File&);

    // What's chosen in the playlist shown.
    std::vector<int> selected;
    void setSelection (std::vector<int>);
    std::vector<std::string> selectedLocations();

    //==========================================================================
    // The library.
    void addFolder (const juce::File&);
    void removeFolder (const juce::String&);
    void rescan (const juce::StringArray& folders = {});
    bool scanning() const { return scanner.busy(); }
    juce::String scanStatus;
    // Tags changed on disk (by the tag editor or a job): the library and the views learn it.
    void tracksChanged (const std::vector<std::string>& locations);
    void fileMoved (const std::string& from, const std::string& to);
    // Every change to tags or names goes through these two, so it can be undone (0041). `title` is
    // the command's name. `join`: with the last step of that title, if it was just now.
    tagio::Report changeTags (const juce::String& title, const std::vector<std::pair<std::string, Tags>>& wanted, bool join = false);
    int moveFiles (const juce::String& title, const std::vector<FileMove>&, juce::StringArray& failed);   // returns how many
    Changes changes;
    // Copies of a song moved to the Trash (0044). What named one names the one that's kept ("" for none).
    // Nothing goes unless it's as it was when it was found, and the one kept is there and is another file.
    struct Copy { std::string location, kept; std::int64_t size = 0, modified = 0; };
    int trashCopies (const std::vector<Copy>&);
    std::function<bool (const juce::File&)> moveToTrash = [] (const juce::File& f) { return kp::moveToTrash (f); };   // the tests have a bin of their own
    // What's been listened to, to find songs that sound the same, until the player's closed.
    std::unordered_map<std::string, std::string> soundPrints;
    static std::string printKey (const Track& t) { return std::to_string (t.modified) + "/" + std::to_string (t.fileSize) + "/" + t.location; }
    // "Edit Tags (12 Files)", or "" with nothing to undo (or redo).
    juce::String nextChange (bool undoing) const;
    bool isOld (bool undoing) const;      // made a while ago: asked about before it's undone
    void undoChange() { change (true); }
    void redoChange() { change (false); }

    //==========================================================================
    // The message line.
    void say (const juce::String&, bool important = false);
    juce::String messageText;
    bool messageImportant = false;

    // Whether there's a newer player (0029): GitHub asked in the background, as the player
    // starts, unless Preferences say not. No answer, or nothing newer, says nothing.
    void askAboutUpdates();
    void heardAboutUpdates (const juce::String& answer);
    std::optional<updates::Release> newRelease;   // shown in the message line until dismissed

    void saveAll();
    void loadAddons();
    juce::String importAddon (const juce::File&);   // "" or why not
    juce::StringArray addonConsole;

    // addons::Api
    double position() override { return player.position(); }
    bool isPlaying() override { return playing() && ! paused(); }
    bool isPaused() override { return paused(); }
    double volumeDb() override { return volume(); }
    void setVolumeDb (double v) override { setVolume (v); }
    std::optional<Track> nowPlaying() override { return nowPlayingTrack(); }
    std::vector<Track> query (const std::string&) override;
    int libraryCount() override { return (int) library.shown(); }
    std::vector<std::string> playlistNames() override;
    int activePlaylist() override { return playlists.active; }
    void setActivePlaylist (int i) override { choosePlaylist (i); }
    std::vector<Track> playlistItems (int) override;
    int createPlaylist (const std::string& name) override { return newPlaylist (juce::String::fromUTF8 (name.c_str())); }
    void addToPlaylist (int p, const std::vector<std::string>& l) override { addLocations (p, l); }
    void clearPlaylist (int) override;
    void queue (const std::string& location) override;
    std::vector<Track> selection() override;
    std::optional<Track> readTrack (const std::string& location) override;
    bool writeTags (const std::string& location, const Tags&) override;
    void message (const std::string& m) override { say (juce::String::fromUTF8 (m.c_str())); }
    void print (const std::string& addon, const std::string& text) override;
    std::string settingsGet (const std::string& addon, const std::string& key) override;
    void settingsSet (const std::string& addon, const std::string& key, const std::string& value) override;

private:
    juce::ListenerList<Listener> listeners;
    LibraryScanner scanner;
    FolderWatcher watcher;
    std::unordered_map<std::string, Track> outside;   // tracks not in the library, read once
    Navigator navigator;
    int nowIndex = -1;
    std::int64_t nextToken = 1;
    struct Placed { int playlist, index; std::string location; std::int64_t queued = 0; };   // queued: its id in upNext, if it came from there
    std::unordered_map<std::int64_t, Placed> tokens;
    std::unordered_map<std::string, double> measuredGain;   // dB, scanned on the fly
    std::set<std::string> measuring;
    std::optional<Track> nowTrack;
    std::int64_t nowToken = 0;        // the play being heard, for counting: from when, how long it is, and whether it's counted
    std::int64_t nowSince = 0;
    double nowFrom = 0, nowLength = 0;
    bool nowCounted = false;
    void countHeard();
    void playsHaveChanged (const std::vector<std::string>& locations);
    std::pair<int, int> placeOf (const std::string& location);
    int heldBack = -1;                // the playlist playing, if plays have changed what it holds since
    bool playsDirty = false;
    bool savePlays();
    void change (bool undoing);
    void makeWay (const std::vector<FileMove>&);
    void changesHaveChanged();
    bool changesDirty = false;
    int stuck = 0;                    // times in a row the next step couldn't be undone (or redone) at all
    bool quitting = false;
    double startedAt = juce::Time::getMillisecondCounterHiRes() / 1000.0;
    int saveCountdown = 0;
    bool dirty = false, saveFailed = false;
    int awayCountdown = 0;
    // False once this has gone: what a thread posted back does nothing.
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);
    std::shared_ptr<std::atomic<bool>> askingAway = std::make_shared<std::atomic<bool>> (false);
    void watchFolders();
    void lookForAway();
    void tellBrokenPlugins();

    bool alone = false, holdingIt = false, holdFailed = false;   // failed: not tried again until it's next played
    juce::String holdError;
    void keepHold();
    void letGo();
    OutputHold hold;
    bool matching = false;
    int rateBefore = 0, rateGiven = 0;        // the output's before it was first changed (0: it hasn't been), and as it was last
    std::set<int> refused;                    // it says it has them, but it wouldn't change to them
    juce::String outputName;
    void offerRates();
    void matchRate (const Player::Event&);
    void putRateBack();
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    void timerCallback() override;
    void handle (const Player::Event&);
    // What follows a place in a playlist: the first in the queue but `passing` (the one that's asking), or as the order says.
    std::optional<Placed> after (int playlist, int index, bool manual, std::int64_t passing = 0);
    Player::Item itemFor (const Placed&);
    void begin (const Placed&);
    void prepareNext();               // tells the player what follows the track it last asked about
    std::int64_t asking = 0;          // that track's token
    void leaveQueue (std::int64_t id);
    void queueChanged();
    bool takeBack();                  // the next, if it's being read already and isn't the queue's first any more
    std::int64_t given = 0;           // what the player was last told follows: its id in the queue, 0 if it's the playlist's
    std::int64_t nextQueued = 1;
    void cantPlay (const Player::Event&);
    int failures = 0;                 // tracks in a row that couldn't be played, and what was said of the first
    double failedAt = -1000;
    juce::String firstFailure;
    std::int64_t sinceStop = 0;       // tokens before this were made ready before the last stop
    double gainFor (const Track&) const;
    void measureLater (const Track&, std::int64_t token);
    std::vector<std::string> albumKeys (const Playlist&);
    void notifyPlaylists();
    void loadState();
    juce::String loadNote;   // what was damaged as the player started (0037)
    void applyAudioSettings();
    void expand (const juce::File&, std::vector<std::string>&, int depth = 0);
};

} // namespace kp
