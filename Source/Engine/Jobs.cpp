#include "Jobs.h"
#include "Decoder.h"
#include "KeptFile.h"
#include "Sources.h"
#include "TagIO.h"
#include "TitleFormat.h"

#include <bit>
#include <cmath>
#include <mutex>
#include <set>

namespace kp
{

namespace
{
const char* const cutShort = "reading stopped before the end (check its drive)";
const char* const cantWrite = "the file can't be written (check the disk's free space)";
const char* const itsOwn = "it would replace the original";
} // namespace

juce::File convertTarget (const Track& t, const ConvertOptions& o)
{
    const auto* f = encodeFormat (o.encode.format);
    auto rel = tf::formatPath (o.pattern, t);
    if (rel.empty()) rel = tf::safeFileName (tf::format ("%filename%", t));
    // The pattern's folders with this system's separator.
    const auto relative = juce::String::fromUTF8 (rel.c_str()).replaceCharacter ('/', juce::File::getSeparatorChar());
    return o.folder.getChildFile (relative + "." + (f ? f->extension : std::string ("flac")));
}

namespace
{
// Two names a disk may take for one: most don't tell capitals apart, and a Mac's nor the two ways to write an accent.
juce::String asOneName (const juce::File& f)
{
   #if JUCE_MAC
    return f.getFullPathName().convertToPrecomposedUnicode().toLowerCase();
   #else
    return f.getFullPathName().toLowerCase();
   #endif
}

// The file on disk a track is read from; none for a CD's.
juce::File originalOf (const Track& t)
{
    const auto path = juce::String::fromUTF8 (location::container (t.location).c_str());
    return juce::File::isAbsolutePath (path) ? juce::File (path) : juce::File();
}

// The same file, whatever way it's reached (a link to its folder).
bool sameFile (const juce::File& a, const juce::File& b)
{
    if (a == juce::File() || b == juce::File()) return false;
    if (asOneName (a) == asOneName (b)) return true;
    return a.existsAsFile() && b.existsAsFile() && a.getFileIdentifier() != 0 && a.getFileIdentifier() == b.getFileIdentifier()
        && a.getSize() == b.getSize() && a.getLastModificationTime() == b.getLastModificationTime();
}
} // namespace

namespace
{
// Several songs of a new album make its folder at the same moment, and all but one are told it
// couldn't be made: it's there, or it's tried again (0036).
bool makeFolder (const juce::File& f)
{
    for (int tries = 0; tries < 20; ++tries)
    {
        if (f.createDirectory().wasOk() || f.isDirectory()) return true;
        juce::Thread::sleep (1);
    }
    return false;
}
} // namespace

ConvertPlan planConversion (const std::vector<Track>& tracks, const ConvertOptions& o)
{
    ConvertPlan plan;
    std::set<juce::String> originals, wanted, taken;
    for (auto& t : tracks)
    {
        if (const auto from = originalOf (t); from != juce::File()) originals.insert (asOneName (from));
        plan.targets.push_back (convertTarget (t, o));
        wanted.insert (asOneName (plan.targets.back()));
    }
    for (auto& f : plan.targets)
    {
        if (! taken.insert (asOneName (f)).second)
        {
            // A number no other song's name has either.
            for (int k = 2;; ++k)
            {
                const auto numbered = f.getSiblingFile (f.getFileNameWithoutExtension() + " (" + juce::String (k) + ")" + f.getFileExtension());
                if (wanted.count (asOneName (numbered)) || ! taken.insert (asOneName (numbered)).second) continue;
                f = numbered;
                break;
            }
            ++plan.numbered;
        }
        plan.overOriginal.push_back (originals.count (asOneName (f)) > 0);
    }
    return plan;
}

namespace
{
// Whether what's written beside the sound (tags, a cover) fits: TagLib doesn't say when a
// disk fills, so there has to be plenty first, for it to move things about.
bool roomFor (const juce::File& f, juce::int64 bytes)
{
    const auto need = bytes * 2 + 64 * 1024;
    if (const auto room = KeptFile::roomForTest.load(); room >= 0) return room - f.getSize() >= need;
    return f.getVolumeTotalSize() <= 0 || f.getBytesFreeOnVolume() >= need;   // a volume that doesn't say how big it is: tried
}

using Opener = std::function<std::unique_ptr<juce::InputStream> (juce::String&)>;

bool convertFrom (const Opener& source, const Track& t, const ConvertOptions& o, juce::File& out, juce::String& error, const std::atomic<bool>* cancel, juce::StringArray* lost)
{
    out = o.target != juce::File() ? o.target : convertTarget (t, o);
    if (sameFile (out, originalOf (t))) { error = itsOwn; return false; }
    if (out.existsAsFile() && ! o.overwrite) { error = out.getFileName() + " already exists"; return false; }
    if (! makeFolder (out.getParentDirectory())) { error = "the folder can't be created"; return false; }
    auto in = source (error);
    if (! in) return false;
    auto d = Decoder::open (std::move (in), juce::String::fromUTF8 (location::fileName (t.location).c_str()), error);
    if (! d) return false;
    const int channels = std::clamp (d->info().channels, 1, 8);
    const int rate = d->info().sampleRate;
    d->setOutput (rate, channels);
    // Written beside, then put in place, so a stopped conversion leaves nothing half made. A name
    // of its own each time: two making the same file never write into one another's (0036).
    const auto temp = out.getSiblingFile (".kp-" + juce::Uuid().toString() + ".part" + out.getFileExtension());
    auto enc = Encoder::create (temp, o.encode, rate, channels, error);
    // Whatever goes wrong from here, nothing half made is left.
    const auto giveUp = [&] (const juce::String& why) { enc.reset(); temp.deleteFile(); error = why; return false; };
    if (! enc) return giveUp (juce::String (error));
    const double gain = o.applyReplayGain ? rg::linearGain (rg::read (t), o.replayGain, false) : 1.0;
    const int block = 4096;
    std::vector<float> inter ((size_t) block * (size_t) channels);
    std::vector<std::vector<float>> planar ((size_t) channels, std::vector<float> ((size_t) block));
    std::vector<const float*> ptrs ((size_t) channels);
    for (int c = 0; c < channels; ++c) ptrs[(size_t) c] = planar[(size_t) c].data();
    for (;;)
    {
        if (cancel && cancel->load()) return giveUp ("stopped");
        const int got = d->read (inter.data(), block);
        if (got <= 0) break;
        for (int i = 0; i < got; ++i)
            for (int c = 0; c < channels; ++c)
                planar[(size_t) c][(size_t) i] = (float) (inter[(size_t) i * (size_t) channels + (size_t) c] * gain);
        if (! enc->write (ptrs.data(), got)) return giveUp (cantWrite);
    }
    if (d->failed()) return giveUp (cutShort);
    if (! enc->finish()) return giveUp (cantWrite);
    enc.reset();

    // Tags: the track's, without ReplayGain if it's in the sound now.
    Tags tags = t.tags;
    if (o.applyReplayGain)
        for (auto it = tags.begin(); it != tags.end();)
            it = it->first.rfind ("replaygain_", 0) == 0 || it->first.rfind ("r128_", 0) == 0 ? tags.erase (it) : std::next (it);
    const auto tempLoc = temp.getFullPathName().toStdString();
    juce::String mime;
    const auto cover = o.copyCover ? tagio::embeddedCover (t.location, mime) : juce::MemoryBlock();
    juce::int64 beside = (juce::int64) cover.getSize();
    for (auto& [k, values] : tags) for (auto& v : values) beside += (juce::int64) (k.size() + v.size());
    if (beside > 0 && ! roomFor (temp, beside)) return giveUp (cantWrite);
    juce::String tagError;
    if (! tags.empty() && ! tagio::write (tempLoc, tags, tagError, lost)) return giveUp ("tags can't be written: " + tagError);
    if (! cover.isEmpty() && ! tagio::writeCover (tempLoc, cover, mime)) return giveUp ("the cover can't be written");
    // One at a time: another may have made a file of this name since this began. What's there
    // stays until the moment the new one takes its place (0036).
    static std::mutex placing;
    const std::lock_guard<std::mutex> g (placing);
    if (out.existsAsFile() && ! o.overwrite) return giveUp (out.getFileName() + " already exists");
    if (! temp.replaceFileIn (out)) return giveUp ("the file can't be put in place");
    return true;
}
} // namespace

bool convert (const Track& t, const ConvertOptions& o, juce::File& out, juce::String& error, const std::atomic<bool>* cancel, juce::StringArray* lost)
{
    return convertFrom ([&t] (juce::String& e) { return sources::open (t.location, e); }, t, o, out, error, cancel, lost);
}

bool convert (std::unique_ptr<juce::InputStream> in, const Track& t, const ConvertOptions& o, juce::File& out, juce::String& error, const std::atomic<bool>* cancel, juce::StringArray* lost)
{
    return convertFrom ([&in] (juce::String&) { return std::move (in); }, t, o, out, error, cancel, lost);
}

bool measure (const std::string& location, rg::Result& result, juce::String& error, const std::atomic<bool>* cancel)
{
    auto in = sources::open (location, error);
    return in && measure (std::move (in), juce::String::fromUTF8 (location::fileName (location).c_str()), result, error, cancel);
}

bool measure (std::unique_ptr<juce::InputStream> in, const juce::String& name, rg::Result& result, juce::String& error, const std::atomic<bool>* cancel)
{
    auto d = Decoder::open (std::move (in), name, error);
    if (! d) return false;
    const int channels = std::clamp (d->info().channels, 1, 8);
    d->setOutput (d->info().sampleRate, channels);
    rg::Analyzer a;
    a.prepare (d->info().sampleRate, channels);
    const int block = 8192;
    std::vector<float> inter ((size_t) block * (size_t) channels);
    std::vector<std::vector<float>> planar ((size_t) channels, std::vector<float> ((size_t) block));
    std::vector<const float*> ptrs ((size_t) channels);
    for (int c = 0; c < channels; ++c) ptrs[(size_t) c] = planar[(size_t) c].data();
    for (;;)
    {
        if (cancel && cancel->load()) { error = "stopped"; return false; }
        const int got = d->read (inter.data(), block);
        if (got <= 0) break;
        for (int i = 0; i < got; ++i)
            for (int c = 0; c < channels; ++c) planar[(size_t) c][(size_t) i] = inter[(size_t) i * (size_t) channels + (size_t) c];
        a.process (ptrs.data(), channels, got);
    }
    if (d->failed()) { error = cutShort; return false; }
    result = a.finish();
    return true;
}

bool soundPrint (const std::string& location, std::string& print, juce::String& error, const std::atomic<bool>* cancel)
{
    print.clear();
    auto in = sources::open (location, error);
    if (! in) return false;
    auto d = Decoder::open (std::move (in), juce::String::fromUTF8 (location::fileName (location).c_str()), error);
    if (! d) return false;
    const int rate = d->info().sampleRate, channels = std::clamp (d->info().channels, 1, 8);
    d->setOutput (rate, channels);
    // Two sums made in different ways, of 64 bits each: two songs alike in both by chance won't be met with.
    std::uint64_t a = 0xcbf29ce484222325ull, b = 0x9e3779b97f4a7c15ull;
    std::int64_t frames = 0;
    std::vector<float> block ((size_t) 8192 * (size_t) channels);
    for (;;)
    {
        if (cancel && cancel->load()) { error = "stopped"; return false; }
        const int got = d->read (block.data(), 8192);
        if (got <= 0) break;
        frames += got;
        for (size_t k = 0; k < (size_t) got * (size_t) channels; ++k)
        {
            const auto bits = (std::uint64_t) std::bit_cast<std::uint32_t> (block[k] + 0.0f);   // (-0 is 0)
            a = (a ^ bits) * 0x100000001b3ull;
            b = std::rotl (b + bits * 0xff51afd7ed558ccdull, 29) * 0xc4ceb9fe1a85ec53ull;
        }
    }
    if (d->failed()) { error = cutShort; return false; }
    if (frames == 0) { error = "there's no sound in it"; return false; }
    print = std::to_string (rate) + "/" + std::to_string (channels) + "/" + std::to_string (frames) + "/" + std::to_string (a) + "/" + std::to_string (b);
    return true;
}

bool moveFile (const juce::File& from, const juce::File& to, bool copy, juce::String& error)
{
    if (from == to) return true;
    if (! from.existsAsFile()) { error = from.getFileName() + " not found"; return false; }
    // A change of case only, on a disk that ignores case, is a rename through another name.
    const bool sameButCase = from.getFullPathName().equalsIgnoreCase (to.getFullPathName());
    if (to.exists() && ! sameButCase) { error = to.getFileName() + " already exists"; return false; }
    if (! to.getParentDirectory().createDirectory()) { error = "the folder can't be created"; return false; }
    if (copy) { if (! from.copyFileTo (to)) { error = "it can't be copied"; return false; } return true; }
    if (sameButCase)
    {
        auto between = to.getSiblingFile (".kp-rename-" + juce::String (juce::Random::getSystemRandom().nextInt64()));
        if (! from.moveFileTo (between) || ! between.moveFileTo (to)) { error = "it can't be renamed"; return false; }
        return true;
    }
    if (! from.moveFileTo (to)) { error = "it can't be moved"; return false; }
    // A folder left empty by the move goes too.
    auto dir = from.getParentDirectory();
    for (int k = 0; k < 3 && dir.isDirectory() && dir.getNumberOfChildFiles (juce::File::findFilesAndDirectories, "*") == 0; ++k)
    {
        auto up = dir.getParentDirectory();
        dir.deleteFile();
        dir = up;
    }
    return true;
}

//==============================================================================
Jobs::Jobs() : pool (juce::ThreadPoolOptions().withThreadName ("Kalibre Player jobs")
                         .withNumberOfThreads (std::max (2, juce::SystemStats::getNumCpus() - 1))
                         .withDesiredThreadPriority (juce::Thread::Priority::low)) {}

Jobs::~Jobs() { *alive = false; cancelAll(); pool.removeAllJobs (true, 20000); }

void Jobs::cancelAll()
{
    std::lock_guard<std::mutex> g (lock);
    for (auto& j : jobs) j->cancelled = true;
}

std::vector<std::shared_ptr<Job>> Jobs::running()
{
    std::lock_guard<std::mutex> g (lock);
    jobs.erase (std::remove_if (jobs.begin(), jobs.end(), [] (auto& j) { return j->finished.load(); }), jobs.end());
    return jobs;
}

std::shared_ptr<Job> Jobs::run (const juce::String& title, int count, std::function<void (int, Job&)> work, std::function<void (Job&)> finish, int threads)
{
    auto job = std::make_shared<Job>();
    job->title = title;
    job->total = count;
    {
        std::lock_guard<std::mutex> g (lock);
        jobs.push_back (job);
    }
    if (count == 0)
    {
        job->finished = true;
        juce::MessageManager::callAsync ([job, finish, a = alive] { if (*a && finish) finish (*job); });
        return job;
    }
    // Items are taken in turn by as many workers as asked (all the cores by default).
    auto next = std::make_shared<std::atomic<int>> (0);
    auto workersLeft = std::make_shared<std::atomic<int>> (0);
    const int workers = std::max (1, std::min (count, threads > 0 ? threads : pool.getNumThreads()));
    *workersLeft = workers;
    for (int w = 0; w < workers; ++w)
        pool.addJob ([job, next, workersLeft, work, finish, count, a = alive]
        {
            for (;;)
            {
                const int i = (*next)++;
                if (i >= count || job->cancelled) break;
                work (i, *job);
                ++job->done;
            }
            if (--(*workersLeft) == 0)
                juce::MessageManager::callAsync ([job, finish, a] { job->finished = true; if (*a && finish) finish (*job); });
        });
    return job;
}

} // namespace kp
