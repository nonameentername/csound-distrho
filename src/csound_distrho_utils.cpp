#include "csound_distrho_utils.h"

#if defined(_WIN32)
#include <windows.h>
#elif defined(__linux__)
#include <dlfcn.h>
#include <limits.h>
#include <unistd.h>
#elif defined(__APPLE__)
#include <dlfcn.h>
#include <limits.h>
#include <mach-o/dyld.h>
#endif

#include <filesystem>

START_NAMESPACE_DISTRHO

std::string CsoundDistrhoUtils::get_executable_path() {
#if defined(_WIN32)
    char path[MAX_PATH];
    GetModuleFileName(NULL, path, MAX_PATH);
    return std::string(path);
#elif defined(__linux__)
    char path[PATH_MAX];
    ssize_t len = readlink("/proc/self/exe", path, sizeof(path) - 1);
    if (len != -1) {
        path[len] = '\0';
        return std::string(path);
    }
    return {};
#elif defined(__APPLE__)
    char path[PATH_MAX];
    uint32_t size = sizeof(path);
    if (_NSGetExecutablePath(path, &size) == 0) {
        return std::string(path);
    }
    return {};
#else
    return {};
#endif
}

std::string CsoundDistrhoUtils::get_shared_library_path() {
#if defined(_WIN32)
    HMODULE hModule = nullptr;
    GetModuleHandleEx(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                      (LPCSTR)&get_shared_library_path, &hModule);
    char path[MAX_PATH];
    GetModuleFileName(hModule, path, MAX_PATH);
    return std::string(path);
#elif defined(__linux__) || defined(__APPLE__)
    Dl_info info;
    if (dladdr(reinterpret_cast<void *>(&CsoundDistrhoUtils::get_shared_library_path), &info) && info.dli_fname)
        return std::string(info.dli_fname);
    return {};
#else
    return {};
#endif
}

std::string CsoundDistrhoUtils::get_full_path(const std::string &p_name) {
    using std::filesystem::path;

    path lib_dir = path{get_shared_library_path()}.parent_path();
    path exe_dir = path{get_executable_path()}.parent_path();

    path primary_path = lib_dir / path(p_name);
    path fallback_path = exe_dir / path(p_name);

    if (std::filesystem::exists(primary_path)) {
        return primary_path.string();
    } else {
        return fallback_path.string();
    }
}

END_NAMESPACE_DISTRHO
