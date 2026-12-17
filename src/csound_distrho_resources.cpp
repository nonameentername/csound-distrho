#include "csound_distrho_resources.h"
#include "csound_distrho_utils.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <fcntl.h>
#include <io.h>
#include <windows.h>
#else
#include <dlfcn.h>
#include <fcntl.h>
#include <unistd.h>
#if defined(__linux__)
#include <sys/mman.h>
#endif
#endif

START_NAMESPACE_DISTRHO

namespace {

bool is_safe_relative_path(const std::string &normalized) {
    if (normalized.empty()) {
        return false;
    }
    size_t start = 0;
    while (start < normalized.size()) {
        size_t slash = normalized.find('/', start);
        size_t len = (slash == std::string::npos) ? (normalized.size() - start) : (slash - start);
        if (len == 2 && normalized[start] == '.' && normalized[start + 1] == '.') {
            return false;
        }
        if (slash == std::string::npos) {
            break;
        }
        start = slash + 1;
    }
    return true;
}

bool read_file_bytes(const std::filesystem::path &file_path, std::vector<uint8_t> &out_bytes) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(file_path, ec)) {
        return false;
    }

    std::ifstream file(file_path, std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        return false;
    }

    const std::streamsize size = file.tellg();
    if (size < 0) {
        return false;
    }

    out_bytes.resize(static_cast<size_t>(size));
    file.seekg(0, std::ios::beg);
    if (size > 0 && !file.read(reinterpret_cast<char *>(out_bytes.data()), size)) {
        out_bytes.clear();
        return false;
    }

    return true;
}

#if !defined(_WIN32)
bool write_all_fd(int fd, const uint8_t *data, size_t size) {
    size_t total = 0;
    while (total < size) {
        ssize_t written = write(fd, data + total, size - total);
        if (written <= 0) {
            return false;
        }
        total += static_cast<size_t>(written);
    }
    return true;
}
#endif

} // namespace

ResourceManager &ResourceManager::get_instance() {
    static ResourceManager instance;
    return instance;
}

ResourceManager::~ResourceManager() {
    std::lock_guard<std::mutex> lock(mutex);
    unload_provider();
}

void ResourceManager::unload_provider() {
    if (provider_loaded && provider.destroy != nullptr) {
        provider.destroy(provider.user_data);
    }
    provider = CsoundDistrhoResourceProvider{};
    provider_loaded = false;

    if (library_handle != nullptr) {
#if defined(_WIN32)
        FreeLibrary(static_cast<HMODULE>(library_handle));
#else
        dlclose(library_handle);
#endif
        library_handle = nullptr;
    }
}

void ResourceManager::ensure_initialized() {
    if (initialized) {
        return;
    }
    initialized = true;

    namespace fs = std::filesystem;
    const std::string lib_path = CsoundDistrhoUtils::get_shared_library_path();
    if (!lib_path.empty()) {
        base_dir = fs::path(lib_path).parent_path().string();
    } else {
        const std::string exe_path = CsoundDistrhoUtils::get_executable_path();
        if (!exe_path.empty()) {
            base_dir = fs::path(exe_path).parent_path().string();
        }
    }

    if (base_dir.empty()) {
        return;
    }

#if defined(_WIN32)
    static const char *CANDIDATES[] = {
        "csound_distrho_provider.dll",
        "libcsound_distrho_provider.dll",
    };
#elif defined(__APPLE__)
    static const char *CANDIDATES[] = {
        "libcsound_distrho_provider.dylib",
        "csound_distrho_provider.dylib",
    };
#else
    static const char *CANDIDATES[] = {
        "libcsound_distrho_provider.so",
        "csound_distrho_provider.so",
    };
#endif

    std::error_code ec;
    for (const char *candidate : CANDIDATES) {
        fs::path provider_path = fs::path(base_dir) / candidate;
        if (!fs::is_regular_file(provider_path, ec)) {
            continue;
        }

        const std::string path_str = provider_path.string();
#if defined(_WIN32)
        HMODULE handle = LoadLibraryExA(path_str.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
        if (handle == nullptr) {
            std::fprintf(stderr, "csound-distrho: failed to load resource provider '%s'\n", path_str.c_str());
            continue;
        }
        auto create_fn = reinterpret_cast<CsoundDistrhoProviderCreateFn>(
            GetProcAddress(handle, CSOUND_DISTRHO_PROVIDER_ENTRY_SYMBOL));
#else
        void *handle = dlopen(path_str.c_str(), RTLD_LOCAL | RTLD_NOW);
        if (handle == nullptr) {
            std::fprintf(stderr, "csound-distrho: failed to load resource provider '%s': %s\n", path_str.c_str(),
                         dlerror());
            continue;
        }
        auto create_fn =
            reinterpret_cast<CsoundDistrhoProviderCreateFn>(dlsym(handle, CSOUND_DISTRHO_PROVIDER_ENTRY_SYMBOL));
#endif

        if (create_fn == nullptr) {
            std::fprintf(stderr, "csound-distrho: provider '%s' missing symbol '%s'\n", path_str.c_str(),
                         CSOUND_DISTRHO_PROVIDER_ENTRY_SYMBOL);
#if defined(_WIN32)
            FreeLibrary(handle);
#else
            dlclose(handle);
#endif
            continue;
        }

        CsoundDistrhoResourceProvider candidate_provider{};
        if (!create_fn(base_dir.c_str(), &candidate_provider)) {
            std::fprintf(stderr, "csound-distrho: provider '%s' initialization returned failure\n", path_str.c_str());
#if defined(_WIN32)
            FreeLibrary(handle);
#else
            dlclose(handle);
#endif
            continue;
        }

        if (candidate_provider.abi_version != CSOUND_DISTRHO_PROVIDER_ABI_VERSION ||
            candidate_provider.exists == nullptr || candidate_provider.read == nullptr ||
            candidate_provider.free_buffer == nullptr) {
            std::fprintf(stderr,
                         "csound-distrho: provider '%s' has incompatible ABI version (%u) or missing callbacks\n",
                         path_str.c_str(), candidate_provider.abi_version);
            if (candidate_provider.destroy != nullptr) {
                candidate_provider.destroy(candidate_provider.user_data);
            }
#if defined(_WIN32)
            FreeLibrary(handle);
#else
            dlclose(handle);
#endif
            continue;
        }

        library_handle = handle;
        provider = candidate_provider;
        provider_loaded = true;
        return;
    }
}

std::string ResourceManager::normalize_path(const std::string &path) {
    std::string out = path;
    std::replace(out.begin(), out.end(), '\\', '/');

    if (out.rfind("res://", 0) == 0) {
        out.erase(0, 6);
    }

    while (!out.empty() && out.front() == '/') {
        out.erase(out.begin());
    }

    std::vector<std::string> parts;
    std::stringstream ss(out);
    std::string segment;
    while (std::getline(ss, segment, '/')) {
        if (segment.empty() || segment == ".") {
            continue;
        }
        if (segment == "..") {
            if (!parts.empty() && parts.back() != "..") {
                parts.pop_back();
            } else {
                parts.push_back(segment);
            }
        } else {
            parts.push_back(segment);
        }
    }

    std::string result;
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i > 0) {
            result += '/';
        }
        result += parts[i];
    }
    return result;
}

std::string ResourceManager::resolve_filesystem_path(const std::string &raw_path, const std::string &normalized) const {
    namespace fs = std::filesystem;
    std::error_code ec;

    if (!raw_path.empty()) {
        fs::path raw_fs(raw_path);
        if (raw_fs.is_absolute() && fs::is_regular_file(raw_fs, ec)) {
            return raw_fs.string();
        }
    }

    if (!is_safe_relative_path(normalized)) {
        return {};
    }

    if (!base_dir.empty()) {
        fs::path root = fs::weakly_canonical(fs::path(base_dir), ec);
        if (!ec) {
            fs::path target = fs::weakly_canonical(root / fs::path(normalized), ec);
            if (!ec) {
                const std::string root_str = root.string();
                const std::string target_str = target.string();
                const bool within_root =
                    target_str.rfind(root_str, 0) == 0 &&
                    (target_str.size() == root_str.size() || root_str.back() == '/' || root_str.back() == '\\' ||
                     target_str[root_str.size()] == '/' || target_str[root_str.size()] == '\\');
                if (within_root && fs::is_regular_file(target, ec)) {
                    return target_str;
                }
            }
        }
    }

    const std::string fallback = CsoundDistrhoUtils::get_full_path(normalized);
    if (!fallback.empty() && fs::is_regular_file(fs::path(fallback), ec)) {
        return fallback;
    }

    return {};
}

bool ResourceManager::has_provider() {
    std::lock_guard<std::mutex> lock(mutex);
    ensure_initialized();
    return provider_loaded;
}

bool ResourceManager::exists(const std::string &path) {
    const std::string normalized = normalize_path(path);

    if (!std::filesystem::path(path).is_absolute()) {
        std::lock_guard<std::mutex> lock(mutex);
        ensure_initialized();
        if (provider_loaded && is_safe_relative_path(normalized)) {
            if (provider.exists(provider.user_data, normalized.c_str()) != 0) {
                return true;
            }
        }
    }

    return !resolve_on_disk(path).empty();
}

std::optional<std::vector<uint8_t>> ResourceManager::read_from_provider(const std::string &path) {
    if (std::filesystem::path(path).is_absolute()) {
        return std::nullopt;
    }

    const std::string normalized = normalize_path(path);

    std::lock_guard<std::mutex> lock(mutex);
    ensure_initialized();
    if (provider_loaded && is_safe_relative_path(normalized)) {
        CsoundDistrhoResourceBuffer buffer{};
        if (provider.read(provider.user_data, normalized.c_str(), &buffer) != 0) {
            std::vector<uint8_t> result;
            if (buffer.data != nullptr && buffer.size > 0) {
                result.assign(buffer.data, buffer.data + buffer.size);
            }
            provider.free_buffer(provider.user_data, &buffer);
            return result;
        }
    }

    return std::nullopt;
}

std::string ResourceManager::resolve_on_disk(const std::string &path) {
    const std::string normalized = normalize_path(path);
    std::lock_guard<std::mutex> lock(mutex);
    ensure_initialized();
    return resolve_filesystem_path(path, normalized);
}

std::optional<std::vector<uint8_t>> ResourceManager::read(const std::string &path) {
    if (auto bytes = read_from_provider(path)) {
        return bytes;
    }

    const std::string fs_path = resolve_on_disk(path);
    if (!fs_path.empty()) {
        std::vector<uint8_t> bytes;
        if (read_file_bytes(std::filesystem::path(fs_path), bytes)) {
            return bytes;
        }
    }

    return std::nullopt;
}

FILE *ResourceManager::open_memory_file(const std::vector<uint8_t> &bytes) {
#if defined(_WIN32)
    char temp_dir[MAX_PATH];
    char temp_file[MAX_PATH];
    if (GetTempPathA(MAX_PATH, temp_dir) == 0) {
        return nullptr;
    }
    if (GetTempFileNameA(temp_dir, "csd", 0, temp_file) == 0) {
        return nullptr;
    }

    HANDLE handle = CreateFileA(temp_file, GENERIC_READ | GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (handle == INVALID_HANDLE_VALUE) {
        return nullptr;
    }

    int fd = _open_osfhandle(reinterpret_cast<intptr_t>(handle), _O_BINARY);
    if (fd < 0) {
        CloseHandle(handle);
        return nullptr;
    }

    FILE *fp = _fdopen(fd, "w+b");
    if (fp == nullptr) {
        _close(fd);
        return nullptr;
    }

    if (!bytes.empty()) {
        if (std::fwrite(bytes.data(), 1, bytes.size(), fp) != bytes.size()) {
            std::fclose(fp);
            return nullptr;
        }
    }
    std::fflush(fp);
    std::rewind(fp);
    return fp;
#else
    if (bytes.empty()) {
        return std::fopen("/dev/null", "rb");
    }

    FILE *fp = fmemopen(nullptr, bytes.size(), "w+b");
    if (fp == nullptr) {
        return nullptr;
    }

    if (std::fwrite(bytes.data(), 1, bytes.size(), fp) != bytes.size()) {
        std::fclose(fp);
        return nullptr;
    }
    std::fflush(fp);
    std::rewind(fp);
    return fp;
#endif
}

int ResourceManager::open_memory_fd(const std::vector<uint8_t> &bytes) {
#if defined(_WIN32)
    char temp_dir[MAX_PATH];
    char temp_file[MAX_PATH];
    if (GetTempPathA(MAX_PATH, temp_dir) == 0) {
        return -1;
    }
    if (GetTempFileNameA(temp_dir, "css", 0, temp_file) == 0) {
        return -1;
    }

    HANDLE handle = CreateFileA(temp_file, GENERIC_READ | GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (handle == INVALID_HANDLE_VALUE) {
        return -1;
    }

    size_t offset = 0;
    while (offset < bytes.size()) {
        DWORD chunk = static_cast<DWORD>(std::min<size_t>(bytes.size() - offset, 0x40000000u));
        DWORD written = 0;
        if (!WriteFile(handle, bytes.data() + offset, chunk, &written, nullptr) || written == 0) {
            CloseHandle(handle);
            return -1;
        }
        offset += written;
    }

    if (SetFilePointer(handle, 0, nullptr, FILE_BEGIN) == INVALID_SET_FILE_POINTER && GetLastError() != NO_ERROR) {
        CloseHandle(handle);
        return -1;
    }

    int fd = _open_osfhandle(reinterpret_cast<intptr_t>(handle), _O_RDONLY | _O_BINARY);
    if (fd < 0) {
        CloseHandle(handle);
        return -1;
    }
    return fd;
#elif defined(__linux__)
    int fd = memfd_create("csound-distrho", MFD_CLOEXEC);
    if (fd < 0) {
        return -1;
    }
    if (!bytes.empty() && !write_all_fd(fd, bytes.data(), bytes.size())) {
        close(fd);
        return -1;
    }
    if (lseek(fd, 0, SEEK_SET) < 0) {
        close(fd);
        return -1;
    }
    return fd;
#else
    const char *tmp_env = std::getenv("TMPDIR");
    std::string tmpl = (tmp_env != nullptr && tmp_env[0] != '\0') ? std::string(tmp_env) : std::string("/tmp");
    if (!tmpl.empty() && tmpl.back() != '/') {
        tmpl += '/';
    }
    tmpl += "csound-distrho-XXXXXX";

    std::vector<char> path_buf(tmpl.begin(), tmpl.end());
    path_buf.push_back('\0');

    int fd = mkstemp(path_buf.data());
    if (fd < 0) {
        return -1;
    }
    unlink(path_buf.data());

    if (!bytes.empty() && !write_all_fd(fd, bytes.data(), bytes.size())) {
        close(fd);
        return -1;
    }
    if (lseek(fd, 0, SEEK_SET) < 0) {
        close(fd);
        return -1;
    }
    return fd;
#endif
}

END_NAMESPACE_DISTRHO
