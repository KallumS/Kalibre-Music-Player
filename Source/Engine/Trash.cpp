#include "Trash.h"

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <shellapi.h>
 #include <string>
#endif

namespace kp
{

bool moveToTrash (const juce::File& f)
{
    if (! f.existsAsFile()) return false;
   #if JUCE_WINDOWS
    if (! f.isOnHardDisk()) return false;
    std::wstring path (f.getFullPathName().toWideCharPointer());
    path.push_back (L'\0');       // a list, ended by a second nought
    SHFILEOPSTRUCTW op {};
    op.wFunc = FO_DELETE;
    op.pFrom = path.c_str();
    // With a warning, if the bin's off or too small and it would be gone for good.
    op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_WANTNUKEWARNING | FOF_NOERRORUI | FOF_SILENT;
    return SHFileOperationW (&op) == 0 && ! op.fAnyOperationsAborted && ! f.exists();
   #else
    return f.moveToTrash() && ! f.exists();
   #endif
}

} // namespace kp
