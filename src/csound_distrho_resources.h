#ifndef CSOUND_DISTRHO_RESOURCES_H
#define CSOUND_DISTRHO_RESOURCES_H

#include "csound_distrho_provider.h"
#include "src/DistrhoDefines.h"

#include <cstdint>
#include <cstdio>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

START_NAMESPACE_DISTRHO

class ResourceManager {
public:
    static ResourceManager &get_instance();

    bool has_provider();
    bool exists(const std::string &path);
    std::optional<std::vector<uint8_t>> read(const std::string &path);
    std::optional<std::vector<uint8_t>> read_from_provider(const std::string &path);
    std::string resolve_on_disk(const std::string &path);

    static std::string normalize_path(const std::string &path);
    static FILE *open_memory_file(const std::vector<uint8_t> &bytes);
    static int open_memory_fd(const std::vector<uint8_t> &bytes);

private:
    ResourceManager() = default;
    ~ResourceManager();

    ResourceManager(const ResourceManager &) = delete;
    ResourceManager &operator=(const ResourceManager &) = delete;

    void ensure_initialized();
    void unload_provider();
    std::string resolve_filesystem_path(const std::string &raw_path, const std::string &normalized) const;

    std::mutex mutex;
    bool initialized = false;
    void *library_handle = nullptr;
    CsoundDistrhoResourceProvider provider{};
    bool provider_loaded = false;
    std::string base_dir;
};

END_NAMESPACE_DISTRHO

#endif // CSOUND_DISTRHO_RESOURCES_H
