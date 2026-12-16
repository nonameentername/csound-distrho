#ifndef CSOUND_DISTRHO_UI_H
#define CSOUND_DISTRHO_UI_H

#include "DistrhoPluginInfo.h"
#include "DistrhoUI.hpp"
#include "csound_distrho_plugin_info.h"

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace choc::ui {
class WebView;
}

START_NAMESPACE_DISTRHO

class CsoundDistrhoUI : public UI {
private:
    std::unique_ptr<DistrhoPluginInfo> plugin_info;
    std::unique_ptr<choc::ui::WebView> webview;
    std::string ui_root_dir;

    std::vector<float> parameter_values;
    std::map<std::string, uint32_t> parameter_symbol_to_index;
    std::map<std::string, std::string> state_values;
    uint32_t current_program = 0;

    static constexpr uint32_t MIDI_NOTE_MASK_PARAM_COUNT = 6;
    static constexpr uint32_t MIDI_NOTE_MASK_BITS_PER_PARAM = 22;
    std::array<uint32_t, MIDI_NOTE_MASK_PARAM_COUNT> midi_note_masks{};

    bool webview_ready = false;

    // Platform native container handles (stored opaquely in header)
    void *native_container = nullptr;
    uintptr_t native_window_handle = 0;
#if defined(DISTRHO_OS_MAC)
    void *native_ns_window = nullptr;
#elif !defined(DISTRHO_OS_WINDOWS)
    uintptr_t embed_socket_xid = 0;
    uintptr_t embed_plug_xid = 0;
    uint32_t last_embed_width = 0;
    uint32_t last_embed_height = 0;
#endif

    void init_webview();
    void setup_bindings(choc::ui::WebView &view);
    void setup_native_container();
    void destroy_native_container();

    std::vector<uint8_t> get_active_midi_notes() const;
    void emit_active_midi_notes();

    std::optional<uint32_t> resolve_parameter_index(const std::string &symbol_or_index) const;
    std::optional<std::vector<uint8_t>> read_ui_file(const std::string &request_path, std::string &out_mime_type) const;
    static std::string mime_type_for_extension(const std::string &ext);
    static std::string escape_js_string(const std::string &str);

public:
    CsoundDistrhoUI();
    ~CsoundDistrhoUI() override;

protected:
    void programLoaded(uint32_t index) override;
    void parameterChanged(uint32_t index, float value) override;
    void stateChanged(const char *key, const char *value) override;

    uintptr_t getNativeWindowHandle() const noexcept override;
    void focus() override;
    void sizeChanged(uint width, uint height) override;
    void titleChanged(const char *title) override;
    void visibilityChanged(bool visible) override;
    void uiIdle() override;

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CsoundDistrhoUI)
};

END_NAMESPACE_DISTRHO

#endif
