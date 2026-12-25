#include <grain/Platform/Platform.hpp>

#if defined(__APPLE__)
#include <pthread.h>
#elif defined(__linux__)
#include <sys/syscall.h>
#include <unistd.h>
#else
#include <thread>

namespace {

// Fallback for platforms without a native main-thread query. Initialization
// runs on the initial thread before main().
const std::thread::id g_main_thread_id = std::this_thread::get_id();

} // namespace
#endif

namespace Grain::Platform {

auto isMainThread() -> bool {
#if defined(__APPLE__)
    return pthread_main_np() != 0;
#elif defined(__linux__)
    return syscall(SYS_gettid) == static_cast<long>(getpid());
#else
    return std::this_thread::get_id() == g_main_thread_id;
#endif
}

} // namespace Grain::Platform
