#include "KeptFile.h"

namespace kp
{

std::atomic<std::int64_t> KeptFile::roomForTest { -1 };

KeptFile::KeptFile (const juce::File& f) : file (f)
{
    file.deleteFile();
    out = std::make_unique<juce::FileOutputStream> (file);
    failed = ! out->openedOk();
}

bool KeptFile::write (const void* data, size_t n)
{
    if (failed || closed) return false;
    const auto room = roomForTest.load();
    if (room >= 0 && position + (juce::int64) n > room) { failed = true; return false; }
    if (! out->write (data, n)) { failed = true; return false; }
    position += (juce::int64) n;
    longest = std::max (longest, position);
    return true;
}

void KeptFile::flush()
{
    if (closed) return;
    out->flush();
    if (out->getStatus().failed()) failed = true;
}

bool KeptFile::setPosition (juce::int64 p)
{
    if (closed) return false;
    flush();
    if (failed || ! out->setPosition (p)) return false;
    position = p;
    return true;
}

bool KeptFile::close()
{
    if (! closed)
    {
        flush();
        out.reset();
        closed = true;
        // What the disk says, whatever the stream did.
        if (file.getSize() != longest) failed = true;
    }
    return ! failed;
}

bool replaceText (const juce::File& f, const juce::String& text)
{
    // Written beside, then put in place: a crash or a full disk never loses the one before.
    const juce::TemporaryFile temp (f);
    {
        KeptFile out (temp.getFile());
        const auto* utf8 = text.toRawUTF8();
        out.write (utf8, text.getNumBytesAsUTF8());
        if (! out.close()) return false;
    }
    return temp.overwriteTargetFileWithTemporary();
}

} // namespace kp
