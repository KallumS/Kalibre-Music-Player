#include "LibraryScanner.h"
#include "Sources.h"
#include "TagIO.h"

#include <set>

namespace kp
{

LibraryScanner::LibraryScanner() : juce::Thread ("Kalibre Player library") {}
LibraryScanner::~LibraryScanner() { *alive = false; cancel(); }

void LibraryScanner::cancel()
{
    signalThreadShouldExit();
    stopThread (10000);
}

juce::StringArray LibraryScanner::stop()
{
    cancel();
    return finished ? juce::StringArray() : folders;
}

void LibraryScanner::scan (const juce::StringArray& f, std::unordered_map<std::string, Known> k)
{
    cancel();
    folders = f;
    known = std::move (k);
    finished = false;
    startThread (juce::Thread::Priority::low);
}

void LibraryScanner::deliver (Batch b)
{
    juce::MessageManager::callAsync ([this, a = alive, b = std::move (b)]() mutable { if (*a && onBatch) onBatch (std::move (b)); });
}

bool LibraryScanner::isAway (const juce::String& folder)
{
    const juce::File dir (folder);
    return ! dir.isDirectory() || dir.getNumberOfChildFiles (juce::File::findFilesAndDirectories) == 0;
}

void LibraryScanner::run()
{
    std::set<std::string> seen;
    // The files first, so progress can be told.
    std::vector<juce::File> files;
    for (auto& folder : folders)
    {
        const juce::File dir (folder);
        if (! dir.isDirectory()) continue;
        for (const auto& entry : juce::RangedDirectoryIterator (dir, true, "*", juce::File::findFiles, juce::File::FollowSymlinks::noCycles))
        {
            if (threadShouldExit()) return;
            const auto f = entry.getFile();
            const auto ext = f.getFileExtension().fromFirstOccurrenceOf (".", false, false).toStdString();
            if (f.getFileName().startsWithChar ('.')) continue;
            if (isAudioExtension (ext) || isArchiveExtension (ext)) files.push_back (f);
        }
    }

    Batch batch;
    auto send = [&] (bool force)
    {
        if (force || batch.found.size() >= 200)
        {
            deliver (std::move (batch));
            batch = {};
        }
    };
    int index = 0;
    for (auto& f : files)
    {
        if (threadShouldExit()) return;
        ++index;
        const auto path = f.getFullPathName().toStdString();
        const auto mod = f.getLastModificationTime().toMilliseconds();
        const auto size = f.getSize();
        const auto ext = f.getFileExtension().fromFirstOccurrenceOf (".", false, false).toStdString();
        if (index % 50 == 0) { batch.status = "Reading " + juce::String (index) + " of " + juce::String ((int) files.size()) + juce::String::fromUTF8 ("\xe2\x80\xa6"); send (true); }

        if (isArchiveExtension (ext))
        {
            juce::String error;
            auto entries = sources::list (f, error);
            for (auto& e : entries)
            {
                const auto loc = location::archive (path, e.path);
                seen.insert (loc);
                auto it = known.find (loc);
                if (it != known.end() && it->second.modified == mod && it->second.size == size) continue;
                Track t;
                if (tagio::read (loc, t, error)) { batch.found.push_back (std::move (t)); send (false); }
            }
            continue;
        }
        seen.insert (path);
        auto it = known.find (path);
        if (it != known.end() && it->second.modified == mod && it->second.size == size) continue;
        Track t;
        juce::String error;
        if (tagio::read (path, t, error)) { batch.found.push_back (std::move (t)); send (false); }
    }
    // Asked last, so a drive unplugged while it was being read is away too.
    const auto slashed = [] (const juce::String& f) { auto s = f.replaceCharacter ('\\', '/'); return s.endsWithChar ('/') ? s : s + "/"; };
    juce::StringArray awayFolders, looked;
    for (auto& f : folders)
    {
        // One that's there with nothing in it is away only if there was music in it.
        const auto inside = slashed (f);
        looked.add (inside);
        const bool away = isAway (f)
            && (! juce::File (f).isDirectory()
                || std::any_of (known.begin(), known.end(), [&] (auto& k) { return juce::String::fromUTF8 (location::container (k.first).c_str()).replaceCharacter ('\\', '/').startsWith (inside); }));
        (away ? batch.away : batch.here).push_back (f.toStdString());
        if (away) awayFolders.add (inside);
    }
    // What the library has in these folders that's no longer there. Nothing in a folder that's away has gone.
    for (auto& [loc, k] : known)
    {
        if (seen.count (loc)) continue;
        const auto container = juce::String::fromUTF8 (location::container (loc).c_str()).replaceCharacter ('\\', '/');
        const auto holds = [&container] (const juce::String& folder) { return container.startsWith (folder); };
        if (std::any_of (awayFolders.begin(), awayFolders.end(), holds)) continue;
        if (std::any_of (looked.begin(), looked.end(), holds)) batch.gone.push_back (loc);
    }
    batch.finished = true;
    batch.status = {};
    send (true);
    finished = true;
}

} // namespace kp
