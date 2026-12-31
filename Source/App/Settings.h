/*
    Settings - what the player remembers between runs, in
    ~/Library/Application Support/Kalibre Player: Settings.xml for choices,
    and beside it the library, the playlists, the layout, the plug-in chain
    and the add-ons.

    The library and the playlists are kept with copies of themselves, in
    Backups (0037): the save before the last, and the first of each of the
    last seven days. One found damaged is put aside, never written over, and
    the newest copy that's whole takes its place.
*/

#pragma once

#include <juce_data_structures/juce_data_structures.h>

#include <functional>
#include <map>
#include <set>

namespace kp
{

class Settings
{
public:
    // `folder` empty: the usual place. The tests give one of their own.
    explicit Settings (const juce::File& folder = {});
    ~Settings();

    juce::File folder() const { return dir; }
    juce::File file (const juce::String& name) const { return dir.getChildFile (name); }
    juce::File addonsFolder() const { return dir.getChildFile ("Add-ons"); }

    juce::String get (const juce::String& key, const juce::String& fallback = {}) const;
    int getInt (const juce::String& key, int fallback) const;
    double getDouble (const juce::String& key, double fallback) const;
    bool getBool (const juce::String& key, bool fallback) const;
    void set (const juce::String& key, const juce::var& value);
    std::unique_ptr<juce::XmlElement> getXml (const juce::String& key) const;
    void setXml (const juce::String& key, const juce::XmlElement*);
    bool save();

    // Text kept in a file of its own (the library, the playlists).
    // `read` takes a text in: 0 if it was whole, how many damaged parts it left out, or -1 if
    // nothing could be read (what it fills is then as new). Tried on the file, then on its copies.
    // Returns what to tell the musician; "" when all's well.
    juce::String load (const juce::String& name, const std::function<int (const juce::String&)>& read);
    bool store (const juce::String& name, const juce::String& text);   // false: not saved, and the one before is as it was
    juce::File backupsFolder() const { return dir.getChildFile ("Backups"); }
    juce::String loadNote;   // what to tell of Settings.xml itself, read as this is made

private:
    juce::File dir;
    std::unique_ptr<juce::PropertiesFile> props;
    struct Stored { juce::int64 hash, bytes; };
    std::map<juce::String, Stored> whole;   // the files known to be whole on disk, and what's in them
    std::set<juce::String> notOurs;         // damaged, and couldn't be put aside: not written over
    juce::File copyOf (const juce::String& name, const juce::String& which) const;
    juce::Array<juce::File> dailyCopies (const juce::String& name) const;   // newest first
    void keepToday (const juce::String& name) const;
};

} // namespace kp
