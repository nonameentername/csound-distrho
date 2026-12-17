#ifndef CSOUND_DISTRHO_PROVIDER_H
#define CSOUND_DISTRHO_PROVIDER_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CSOUND_DISTRHO_PROVIDER_ABI_VERSION 1u
#define CSOUND_DISTRHO_PROVIDER_ENTRY_SYMBOL "csound_distrho_create_provider"

#if defined(_WIN32)
#define CSOUND_DISTRHO_PROVIDER_EXPORT __declspec(dllexport)
#elif defined(__GNUC__) || defined(__clang__)
#define CSOUND_DISTRHO_PROVIDER_EXPORT __attribute__((visibility("default")))
#else
#define CSOUND_DISTRHO_PROVIDER_EXPORT
#endif

/**
 * Raw byte buffer returned by a resource provider's read() callback.
 * Memory is owned by the provider and must be released via free_buffer().
 */
typedef struct CsoundDistrhoResourceBuffer {
    uint8_t *data;
    size_t size;
} CsoundDistrhoResourceBuffer;

/**
 * Pluggable resource provider vtable filled by csound_distrho_create_provider().
 *
 * All resource paths passed to exists() and read() are normalized forward-slash
 * relative paths (e.g. "distrho_plugin_info.json", "default.csd",
 * "samples/piano.wav", "ui/index.html") without leading "/", "./", or "res://".
 */
typedef struct CsoundDistrhoResourceProvider {
    uint32_t abi_version;
    void *user_data;

    /** Required: returns non-zero if the resource exists, 0 otherwise. */
    int (*exists)(void *user_data, const char *path);

    /** Required: populates out_buffer with the resource bytes; returns non-zero on success. */
    int (*read)(void *user_data, const char *path, CsoundDistrhoResourceBuffer *out_buffer);

    /** Required: releases a buffer previously allocated by read(). */
    void (*free_buffer)(void *user_data, CsoundDistrhoResourceBuffer *buffer);

    /** Optional: releases provider resources when the plugin unloads. */
    void (*destroy)(void *user_data);
} CsoundDistrhoResourceProvider;

/**
 * Entry point exported by a dynamically loaded provider shared library:
 *   Linux:   libcsound_distrho_provider.so   (or csound_distrho_provider.so)
 *   macOS:   libcsound_distrho_provider.dylib (or csound_distrho_provider.dylib)
 *   Windows: csound_distrho_provider.dll     (or libcsound_distrho_provider.dll)
 *
 * base_dir is the directory containing the plugin binary.
 * Returns non-zero on success after populating *out_provider.
 */
typedef int (*CsoundDistrhoProviderCreateFn)(const char *base_dir, CsoundDistrhoResourceProvider *out_provider);

#ifdef __cplusplus
}
#endif

#endif // CSOUND_DISTRHO_PROVIDER_H
