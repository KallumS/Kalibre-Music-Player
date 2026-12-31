#include "Settings.h"
#include "KeptFile.h"

#include <algorithm>

namespace kp
{

Settings::Settings (const juce::File& folder)
{
    dir = folder != juce::File() ? folder
        : juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
             #if JUCE_MAC
              .getChildFile ("Application Support")
             #endif
              .getChildFile ("Kalibre Player");
    dir.createDirectory();
    juce::PropertiesFile::Options o;
    o.millisecondsBeforeSaving = 2000;
    o.storageFormat = juce::PropertiesFile::storeAsXML;
    loadNote = load ("Settings.xml", [] (const juce::String& text) { const auto x = juce::parseXML (text); return x != nullptr && x->hasTagName ("PROPERTIES") ? 0 : -1; });
    props = std::make_unique<juce::PropertiesFile> (dir.getChildFile ("Settings.xml"), o);
}

Settings::~Settings() { save(); }

juce::String Settings::get (const juce::String& k, const juce::String& f) const { return props->getValue (k, f); }
int Settings::getInt (const juce::String& k, int f) const { return props->getIntValue (k, f); }
double Settings::getDouble (const juce::String& k, double f) const { return props->getDoubleValue (k, f); }
bool Settings::getBool (const juce::String& k, bool f) const { return props->getBoolValue (k, f); }
void Settings::set (const juce::String& k, const juce::var& v) { props->setValue (k, v); }
std::unique_ptr<juce::XmlElement> Settings::getXml (const juce::String& k) const { return props->getXmlValue (k); }
void Settings::setXml (const juce::String& k, const juce::XmlElement* x) { props->setValue (k, x); }
bool Settings::save() { return props->saveIfNeeded(); }

//==============================================================================
// Files with copies of themselves (0037).

namespace
{
// Whole or not at all: a copy half made never takes a good one's place.
bool copyWhole (const juce::File& from, const juce::File& to)
{
    if (! to.getParentDirectory().createDirectory()) return false;
    const auto half = to.getSiblingFile (to.getFileName() + ".part");
    if (from.copyFileTo (half) && half.getSize() == from.getSize() && half.replaceFileIn (to)) return true;
    half.deleteFile();
    return false;
}
} // namespace

juce::File Settings::copyOf (const juce::String& name, const juce::String& which) const
{
    const auto f = dir.getChildFile (name);
    return backupsFolder().getChildFile (f.getFileNameWithoutExtension() + " " + which + f.getFileExtension());
}

juce::Array<juce::File> Settings::dailyCopies (const juce::String& name) const
{
    auto found = backupsFolder().findChildFiles (juce::File::findFiles, false, copyOf (name, "2*-*-*").getFileName());
    std::sort (found.begin(), found.end(), [] (const juce::File& a, const juce::File& b) { return a.getFileName() > b.getFileName(); });
    return found;
}

void Settings::keepToday (const juce::String& name) const
{
    const auto today = copyOf (name, juce::Time::getCurrentTime().formatted ("%Y-%m-%d"));
    if (today.existsAsFile() || ! copyWhole (dir.getChildFile (name), today)) return;
    const auto all = dailyCopies (name);
    for (int k = 7; k < all.size(); ++k) all[k].deleteFile();
}

juce::String Settings::load (const juce::String& name, const std::function<int (const juce::String&)>& read)
{
    const auto f = dir.getChildFile (name);
    const bool there = f.existsAsFile();
    const auto text = there ? f.loadFileAsString() : juce::String();
    if (there && read (text) == 0)
    {
        whole[name] = { text.hashCode64(), f.getSize() };
        keepToday (name);
        return {};
    }

    auto copies = dailyCopies (name);
    if (const auto last = copyOf (name, "previous"); last.existsAsFile()) copies.insert (0, last);
    if (! there && copies.isEmpty()) return {};   // the first start

    // Put aside, never written over: someone may get more out of it.
    if (there)
    {
        const auto aside = copyOf (name, "damaged " + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H%M%S")).getNonexistentSibling();
        if (! backupsFolder().createDirectory() || ! f.moveFileTo (aside)) notOurs.insert (name);
    }
    const auto was = name + (there ? " was damaged" : " was missing");
    const auto kept = juce::String (there && notOurs.count (name) == 0 ? " The damaged file is kept in the Backups folder." : "");
    for (auto& c : copies)
    {
        const auto copied = c.loadFileAsString();
        if (read (copied) != 0) continue;
        const auto when = c.getLastModificationTime();
        if (notOurs.count (name) == 0) store (name, copied);
        return was + ". The copy from " + when.formatted ("%d %B %Y, %H:%M") + " is used instead." + kept;
    }
    const int bad = read (text);
    if (! there) return {};
    if (bad > 0) return was + ". " + juce::String (bad) + (bad == 1 ? " part of it is" : " parts of it are") + " left out; the rest is as it was." + kept;
    return was + " and can't be read, and there's no copy of it." + kept;
}

bool Settings::store (const juce::String& name, const juce::String& text)
{
    if (notOurs.count (name)) return false;
    const auto f = dir.getChildFile (name);
    const Stored now { text.hashCode64(), (juce::int64) text.getNumBytesAsUTF8() };
    const auto was = whole.find (name);
    const bool good = was != whole.end() && f.existsAsFile() && f.getSize() == was->second.bytes;
    if (good && was->second.hash == now.hash && was->second.bytes == now.bytes) return true;   // nothing new to save
    if (good) copyWhole (f, copyOf (name, "previous"));
    if (! replaceText (f, text)) return false;
    whole[name] = now;
    keepToday (name);
    return true;
}

} // namespace kp
