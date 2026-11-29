#include "XErrors.h"

#include <X11/Xlib.h>

#include <atomic>
#include <cstdio>

namespace kp
{
namespace
{
std::atomic<int> noted { 0 };

int quietly (Display*, XErrorEvent* e)
{
    ++noted;
    if (e != nullptr) std::fprintf (stderr, "X error %d (request %d) passed over\n", (int) e->error_code, (int) e->request_code);
    return 0;
}
} // namespace

void keepXErrorsQuiet() { XSetErrorHandler (quietly); }
int xErrorsNoted() { return noted.load(); }
} // namespace kp
