#include "csound_distrho_ui.h"
#include "csound_distrho_resources.h"
#include "csound_distrho_utils.h"

#include <choc/gui/choc_WebView.h>
#include <choc/text/choc_JSON.h>

#if defined(DISTRHO_OS_MAC)
#include <choc/platform/choc_ObjectiveCHelpers.h>
#elif defined(DISTRHO_OS_WINDOWS)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <gdk/gdkx.h>
#include <gtk/gtk.h>
#include <gtk/gtkx.h>
#include <webkit2/webkit2.h>
#undef KeyPress
#undef Status
#undef None
#undef Bool
#endif

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

START_NAMESPACE_DISTRHO

namespace {

// clang-format off
static const char *BRIDGE_INIT_SCRIPT = R"JS(
(function() {
  if (window.csoundDistrho) return;

  const paramListeners = [];
  const stateListeners = [];
  const programListeners = [];
  const midiNotesListeners = [];

  window.csoundDistrho = {
    getPluginInfo: () => window._csoundDistrho_getPluginInfo(),
    getParameters: () => window._csoundDistrho_getParameters(),
    getActiveNotes: () => window._csoundDistrho_getActiveNotes(),
    setParameter: (id, value) => window._csoundDistrho_setParameter(id, Number(value)),
    beginEdit: (id) => window._csoundDistrho_editParameter(id, true),
    endEdit: (id) => window._csoundDistrho_editParameter(id, false),
    setState: (key, value) => window._csoundDistrho_setState(String(key), String(value)),
    sendNote: (channel, note, velocity) =>
      window._csoundDistrho_sendNote(Number(channel), Number(note), Number(velocity)),
    resize: (width, height) => window._csoundDistrho_resize(Number(width), Number(height)),

    onParameterChanged: (cb) => {
      if (typeof cb === 'function') paramListeners.push(cb);
      return () => {
        const idx = paramListeners.indexOf(cb);
        if (idx >= 0) paramListeners.splice(idx, 1);
      };
    },
    onStateChanged: (cb) => {
      if (typeof cb === 'function') stateListeners.push(cb);
      return () => {
        const idx = stateListeners.indexOf(cb);
        if (idx >= 0) stateListeners.splice(idx, 1);
      };
    },
    onProgramLoaded: (cb) => {
      if (typeof cb === 'function') programListeners.push(cb);
      return () => {
        const idx = programListeners.indexOf(cb);
        if (idx >= 0) programListeners.splice(idx, 1);
      };
    },
    onMidiNotesChanged: (cb) => {
      if (typeof cb === 'function') midiNotesListeners.push(cb);
      return () => {
        const idx = midiNotesListeners.indexOf(cb);
        if (idx >= 0) midiNotesListeners.splice(idx, 1);
      };
    },

    _emitParameterChanged: (index, symbol, value) => {
      const detail = { index, symbol, value };
      for (const cb of paramListeners) {
        try { cb(detail); } catch (e) { console.error(e); }
      }
      window.dispatchEvent(new CustomEvent('csound-distrho:parameter', { detail }));
    },
    _emitStateChanged: (key, value) => {
      const detail = { key, value };
      for (const cb of stateListeners) {
        try { cb(detail); } catch (e) { console.error(e); }
      }
      window.dispatchEvent(new CustomEvent('csound-distrho:state', { detail }));
    },
    _emitProgramLoaded: (index) => {
      const detail = { index };
      for (const cb of programListeners) {
        try { cb(detail); } catch (e) { console.error(e); }
      }
      window.dispatchEvent(new CustomEvent('csound-distrho:program', { detail }));
    },
    _emitMidiNotesChanged: (notes) => {
      for (const cb of midiNotesListeners) {
        try { cb(notes); } catch (e) { console.error(e); }
      }
      window.dispatchEvent(new CustomEvent('csound-distrho:midi-notes', { detail: { notes } }));
    }
  };
})();
)JS";

static const char *DEFAULT_UI_HTML = R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8" />
  <meta name="viewport" content="width=device-width, initial-scale=1.0" />
  <title>CsoundDistrho</title>
  <style>
    :root {
      --bg: #12141a;
      --panel: #1b1f29;
      --border: #2b3242;
      --text: #e6ebf5;
      --muted: #8b95aa;
      --accent: #4f8cff;
    }
    * { box-sizing: border-box; user-select: none; }
    body {
      margin: 0;
      padding: 16px;
      font-family: system-ui, -apple-system, sans-serif;
      background: var(--bg);
      color: var(--text);
    }
    h1 { margin: 0 0 4px; font-size: 18px; }
    .sub { color: var(--muted); font-size: 12px; margin-bottom: 16px; }
    .panel {
      background: var(--panel);
      border: 1px solid var(--border);
      border-radius: 8px;
      padding: 12px;
      margin-bottom: 12px;
    }
    .param { display: flex; align-items: center; gap: 10px; margin: 8px 0; }
    .param label { width: 120px; font-size: 13px; }
    .param input[type=range] { flex: 1; accent-color: var(--accent); }
    .param .val { width: 56px; text-align: right; font-size: 12px; color: var(--muted); font-variant-numeric: tabular-nums; }
  </style>
</head>
<body>
  <h1 id="title">CsoundDistrho</h1>
  <div id="desc" class="sub">Built-in fallback UI</div>
  <div id="params" class="panel"></div>
  <script>
    (async () => {
      if (!window.csoundDistrho) return;
      const info = await window.csoundDistrho.getPluginInfo();
      const values = await window.csoundDistrho.getParameters();
      document.getElementById('title').textContent = info.name || 'CsoundDistrho';
      document.getElementById('desc').textContent = info.description || '';
      const container = document.getElementById('params');
      const inputs = {};
      (info.parameters || []).forEach((p, idx) => {
        const row = document.createElement('div');
        row.className = 'param';
        const label = document.createElement('label');
        label.textContent = p.name;
        const slider = document.createElement('input');
        slider.type = 'range';
        slider.min = p.min;
        slider.max = p.max;
        slider.step = (p.max - p.min) / 1000 || 0.001;
        slider.value = values[idx] !== undefined ? values[idx] : p.default;
        const val = document.createElement('span');
        val.className = 'val';
        val.textContent = Number(slider.value).toFixed(2);
        slider.addEventListener('pointerdown', () => window.csoundDistrho.beginEdit(idx));
        slider.addEventListener('pointerup', () => window.csoundDistrho.endEdit(idx));
        slider.addEventListener('input', () => {
          const v = Number(slider.value);
          val.textContent = v.toFixed(2);
          window.csoundDistrho.setParameter(idx, v);
        });
        inputs[idx] = { slider, val };
        row.append(label, slider, val);
        container.appendChild(row);
      });
      window.csoundDistrho.onParameterChanged(({ index, value }) => {
        const entry = inputs[index];
        if (entry) {
          entry.slider.value = value;
          entry.val.textContent = Number(value).toFixed(2);
        }
      });
    })();
  </script>
</body>
</html>
)HTML";
// clang-format on

#if defined(DISTRHO_OS_WINDOWS)
static const char *WIN32_UI_CLASS_NAME = "CsoundDistrhoWebViewHost";

static LRESULT CALLBACK win32_host_wnd_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_SIZE) {
        HWND child = GetWindow(hwnd, GW_CHILD);
        if (child != nullptr) {
            MoveWindow(child, 0, 0, LOWORD(lParam), HIWORD(lParam), TRUE);
        }
        return 0;
    }
    if (msg == WM_CLOSE) {
        auto *ui = reinterpret_cast<CsoundDistrhoUI *>(GetWindowLongPtr(hwnd, GWLP_USERDATA));
        if (ui != nullptr && !ui->isEmbed()) {
            ui->close();
            return 0;
        }
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}
#endif

} // namespace

CsoundDistrhoUI::CsoundDistrhoUI() : UI(DISTRHO_UI_DEFAULT_WIDTH, DISTRHO_UI_DEFAULT_HEIGHT) {
    plugin_info = std::make_unique<DistrhoPluginInfo>();
    plugin_info->load();

    const uint width = static_cast<uint>(std::max(100, plugin_info->ui.width));
    const uint height = static_cast<uint>(std::max(80, plugin_info->ui.height));
    setSize(width, height);
    setTitle(plugin_info->name.c_str());

    parameter_values.resize(plugin_info->parameters.size(), 0.0f);
    for (size_t i = 0; i < plugin_info->parameters.size(); ++i) {
        parameter_values[i] = plugin_info->parameters[i].default_value;
        if (!plugin_info->parameters[i].symbol.empty()) {
            parameter_symbol_to_index[plugin_info->parameters[i].symbol] = static_cast<uint32_t>(i);
        }
    }

    state_values = plugin_info->state_values;
    ui_root_dir = CsoundDistrhoUtils::get_full_path(plugin_info->ui.root);

    init_webview();
    setup_native_container();
}

CsoundDistrhoUI::~CsoundDistrhoUI() {
    webview_ready = false;
    destroy_native_container();
    webview.reset();
#if !defined(DISTRHO_OS_MAC) && !defined(DISTRHO_OS_WINDOWS)
    while (gtk_events_pending()) {
        gtk_main_iteration_do(FALSE);
    }
#endif
}

std::string CsoundDistrhoUI::mime_type_for_extension(const std::string &ext) {
    std::string lower = ext;
    std::transform(lower.begin(), lower.end(), lower.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

    if (lower == ".html" || lower == ".htm")
        return "text/html; charset=utf-8";
    if (lower == ".js" || lower == ".mjs")
        return "application/javascript; charset=utf-8";
    if (lower == ".css")
        return "text/css; charset=utf-8";
    if (lower == ".wasm")
        return "application/wasm";
    if (lower == ".json")
        return "application/json; charset=utf-8";
    if (lower == ".svg")
        return "image/svg+xml";
    if (lower == ".png")
        return "image/png";
    if (lower == ".jpg" || lower == ".jpeg")
        return "image/jpeg";
    if (lower == ".gif")
        return "image/gif";
    if (lower == ".webp")
        return "image/webp";
    if (lower == ".ico")
        return "image/x-icon";
    if (lower == ".woff")
        return "font/woff";
    if (lower == ".woff2")
        return "font/woff2";
    if (lower == ".ttf")
        return "font/ttf";
    if (lower == ".otf")
        return "font/otf";
    if (lower == ".mp3")
        return "audio/mpeg";
    if (lower == ".ogg")
        return "audio/ogg";
    if (lower == ".wav")
        return "audio/wav";
    if (lower == ".txt")
        return "text/plain; charset=utf-8";
    return "application/octet-stream";
}

std::string CsoundDistrhoUI::escape_js_string(const std::string &str) {
    std::string out;
    out.reserve(str.size() + 8);
    for (char c : str) {
        switch (c) {
        case '\\':
            out += "\\\\";
            break;
        case '"':
            out += "\\\"";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\r':
            out += "\\r";
            break;
        case '\t':
            out += "\\t";
            break;
        default:
            out += c;
            break;
        }
    }
    return out;
}

std::optional<uint32_t> CsoundDistrhoUI::resolve_parameter_index(const std::string &symbol_or_index) const {
    auto it = parameter_symbol_to_index.find(symbol_or_index);
    if (it != parameter_symbol_to_index.end()) {
        return it->second;
    }
    try {
        size_t pos = 0;
        unsigned long idx = std::stoul(symbol_or_index, &pos);
        if (pos == symbol_or_index.size() && idx < parameter_values.size()) {
            return static_cast<uint32_t>(idx);
        }
    } catch (...) {
    }
    return std::nullopt;
}

std::optional<std::vector<uint8_t>> CsoundDistrhoUI::read_ui_file(const std::string &request_path,
                                                                  std::string &out_mime_type) const {
    namespace fs = std::filesystem;

    std::string clean_path = request_path;
    const size_t query_pos = clean_path.find_first_of("?#");
    if (query_pos != std::string::npos) {
        clean_path = clean_path.substr(0, query_pos);
    }

    while (!clean_path.empty() && clean_path.front() == '/') {
        clean_path.erase(clean_path.begin());
    }

    if (clean_path.empty()) {
        clean_path = plugin_info->ui.entry;
    }

    const std::string normalized_req = ResourceManager::normalize_path(clean_path);
    const bool safe_req = !normalized_req.empty() && normalized_req.rfind("..", 0) != 0 &&
                          normalized_req.find("/..") == std::string::npos;

    if (safe_req) {
        const std::string normalized_root = ResourceManager::normalize_path(plugin_info->ui.root);
        const std::string provider_path =
            normalized_root.empty() ? normalized_req : (normalized_root + "/" + normalized_req);
        if (auto bytes = ResourceManager::get_instance().read_from_provider(provider_path)) {
            out_mime_type = mime_type_for_extension(fs::path(normalized_req).extension().string());
            return bytes;
        }
    }

    std::error_code ec;
    fs::path root_path = fs::weakly_canonical(fs::path(ui_root_dir), ec);
    if (!ec && fs::exists(root_path, ec) && fs::is_directory(root_path, ec)) {
        fs::path target_path = fs::weakly_canonical(root_path / fs::path(clean_path), ec);
        if (!ec) {
            // Prevent directory traversal outside ui_root_dir
            auto root_str = root_path.string();
            auto target_str = target_path.string();
            if (target_str.rfind(root_str, 0) == 0 && fs::is_regular_file(target_path, ec)) {
                std::ifstream file(target_path, std::ios::binary | std::ios::ate);
                if (file.is_open()) {
                    const std::streamsize size = file.tellg();
                    if (size >= 0) {
                        std::vector<uint8_t> bytes(static_cast<size_t>(size));
                        file.seekg(0, std::ios::beg);
                        if (size == 0 || file.read(reinterpret_cast<char *>(bytes.data()), size)) {
                            out_mime_type = mime_type_for_extension(target_path.extension().string());
                            return bytes;
                        }
                    }
                }
            }
        }
    }

    if (clean_path == plugin_info->ui.entry || clean_path == "index.html") {
        std::string_view html(DEFAULT_UI_HTML);
        out_mime_type = "text/html; charset=utf-8";
        return std::vector<uint8_t>(html.begin(), html.end());
    }

    return std::nullopt;
}

void CsoundDistrhoUI::init_webview() {
#if !defined(DISTRHO_OS_MAC) && !defined(DISTRHO_OS_WINDOWS)
    // WebKitGTK's DMA-BUF / EGL hardware renderer frequently produces blank/unpainted
    // surfaces inside reparented DAW X11 plugin windows (especially on NVIDIA + Mutter).
    g_setenv("WEBKIT_DISABLE_DMABUF_RENDERER", "1", FALSE);
#endif

    choc::ui::WebView::Options options;
    options.enableDebugMode = plugin_info->ui.debug;
    options.acceptsFirstMouseClick = true;

    options.fetchResource = [this](const std::string &path) -> std::optional<choc::ui::WebView::Options::Resource> {
        std::string mime_type;
        auto bytes = read_ui_file(path, mime_type);
        if (!bytes.has_value()) {
            return std::nullopt;
        }
        choc::ui::WebView::Options::Resource res;
        res.data = std::move(*bytes);
        res.mimeType = std::move(mime_type);
        return res;
    };

    options.webviewIsReady = [this](choc::ui::WebView &view) {
#if !defined(DISTRHO_OS_MAC) && !defined(DISTRHO_OS_WINDOWS)
        if (void *handle = view.getViewHandle()) {
            if (WebKitSettings *settings = webkit_web_view_get_settings(WEBKIT_WEB_VIEW(handle))) {
                webkit_settings_set_hardware_acceleration_policy(settings, WEBKIT_HARDWARE_ACCELERATION_POLICY_NEVER);
            }
        }
#endif
        setup_bindings(view);
        webview_ready = true;
        view.navigate("");
    };

    webview = std::make_unique<choc::ui::WebView>(options);
    if (!webview->loadedOK()) {
        std::fprintf(stderr, "csound-distrho: failed to initialize WebView\n");
        webview.reset();
    }
}

void CsoundDistrhoUI::setup_bindings(choc::ui::WebView &view) {
    view.bind("_csoundDistrho_getPluginInfo", [this](const choc::value::ValueView &) -> choc::value::Value {
        auto root = choc::value::createObject("pluginInfo");
        root.setMember("name", plugin_info->name);
        root.setMember("label", plugin_info->label);
        root.setMember("description", plugin_info->description);
        root.setMember("maker", plugin_info->maker);
        root.setMember("version", plugin_info->version);
        root.setMember("uri", plugin_info->uri);

        auto ui_obj = choc::value::createObject("ui");
        ui_obj.setMember("width", static_cast<int32_t>(getWidth()));
        ui_obj.setMember("height", static_cast<int32_t>(getHeight()));
        ui_obj.setMember("resizable", plugin_info->ui.resizable);
        root.setMember("ui", ui_obj);

        auto params = choc::value::createEmptyArray();
        for (size_t i = 0; i < plugin_info->parameters.size(); ++i) {
            const auto &p = plugin_info->parameters[i];
            auto po = choc::value::createObject("parameter");
            po.setMember("index", static_cast<int32_t>(i));
            po.setMember("name", p.name);
            po.setMember("shortName", p.short_name);
            po.setMember("symbol", p.symbol);
            po.setMember("unit", p.unit);
            po.setMember("description", p.description);
            po.setMember("min", static_cast<double>(p.min_value));
            po.setMember("max", static_cast<double>(p.max_value));
            po.setMember("default", static_cast<double>(p.default_value));
            po.setMember("value", static_cast<double>(parameter_values[i]));
            params.addArrayElement(po);
        }
        root.setMember("parameters", params);

        auto programs = choc::value::createEmptyArray();
        for (const auto &prog : plugin_info->programs) {
            programs.addArrayElement(std::string(prog.buffer()));
        }
        root.setMember("programs", programs);
        root.setMember("currentProgram", static_cast<int32_t>(current_program));

        auto states = choc::value::createObject("states");
        for (const auto &kv : state_values) {
            states.setMember(kv.first, kv.second);
        }
        root.setMember("states", states);

        return root;
    });

    view.bind("_csoundDistrho_getParameters", [this](const choc::value::ValueView &) -> choc::value::Value {
        auto arr = choc::value::createEmptyArray();
        for (float v : parameter_values) {
            arr.addArrayElement(static_cast<double>(v));
        }
        return arr;
    });

    view.bind("_csoundDistrho_getActiveNotes", [this](const choc::value::ValueView &) -> choc::value::Value {
        auto arr = choc::value::createEmptyArray();
        for (uint8_t note : get_active_midi_notes()) {
            arr.addArrayElement(static_cast<int32_t>(note));
        }
        return arr;
    });

    view.bind("_csoundDistrho_setParameter", [this](const choc::value::ValueView &args) -> choc::value::Value {
        if (!args.isArray() || args.size() < 2) {
            return choc::value::createBool(false);
        }

        std::optional<uint32_t> index;
        if (args[0].isInt() || args[0].isFloat()) {
            const int64_t raw = args[0].getWithDefault<int64_t>(-1);
            if (raw >= 0 && static_cast<size_t>(raw) < parameter_values.size()) {
                index = static_cast<uint32_t>(raw);
            }
        } else if (args[0].isString()) {
            index = resolve_parameter_index(std::string(args[0].getString()));
        }

        if (!index.has_value()) {
            return choc::value::createBool(false);
        }

        const float value = static_cast<float>(args[1].getWithDefault<double>(0.0));
        parameter_values[*index] = value;
        setParameterValue(*index, value);
        return choc::value::createBool(true);
    });

    view.bind("_csoundDistrho_editParameter", [this](const choc::value::ValueView &args) -> choc::value::Value {
        if (!args.isArray() || args.size() < 2) {
            return choc::value::createBool(false);
        }

        std::optional<uint32_t> index;
        if (args[0].isInt() || args[0].isFloat()) {
            const int64_t raw = args[0].getWithDefault<int64_t>(-1);
            if (raw >= 0 && static_cast<size_t>(raw) < parameter_values.size()) {
                index = static_cast<uint32_t>(raw);
            }
        } else if (args[0].isString()) {
            index = resolve_parameter_index(std::string(args[0].getString()));
        }

        if (!index.has_value()) {
            return choc::value::createBool(false);
        }

        const bool started = args[1].getWithDefault<bool>(false);
        editParameter(*index, started);
        return choc::value::createBool(true);
    });

    view.bind("_csoundDistrho_setState", [this](const choc::value::ValueView &args) -> choc::value::Value {
        if (!args.isArray() || args.size() < 2 || !args[0].isString()) {
            return choc::value::createBool(false);
        }

        const std::string key(args[0].getString());
        const std::string value = args[1].isString() ? std::string(args[1].getString()) : choc::json::toString(args[1]);
        state_values[key] = value;
        setState(key.c_str(), value.c_str());
        return choc::value::createBool(true);
    });

    view.bind("_csoundDistrho_sendNote", [this](const choc::value::ValueView &args) -> choc::value::Value {
        if (!args.isArray() || args.size() < 3) {
            return choc::value::createBool(false);
        }

        const uint8_t channel = static_cast<uint8_t>(std::clamp<int64_t>(args[0].getWithDefault<int64_t>(0), 0, 15));
        const uint8_t note = static_cast<uint8_t>(std::clamp<int64_t>(args[1].getWithDefault<int64_t>(60), 0, 127));
        const uint8_t velocity = static_cast<uint8_t>(std::clamp<int64_t>(args[2].getWithDefault<int64_t>(0), 0, 127));
        sendNote(channel, note, velocity);
        return choc::value::createBool(true);
    });

    view.bind("_csoundDistrho_resize", [this](const choc::value::ValueView &args) -> choc::value::Value {
        if (!args.isArray() || args.size() < 2) {
            return choc::value::createBool(false);
        }

        const uint width = static_cast<uint>(std::max<int64_t>(100, args[0].getWithDefault<int64_t>(getWidth())));
        const uint height = static_cast<uint>(std::max<int64_t>(80, args[1].getWithDefault<int64_t>(getHeight())));
        setSize(width, height);
        return choc::value::createBool(true);
    });

    view.addInitScript(BRIDGE_INIT_SCRIPT);
    view.evaluateJavascript(BRIDGE_INIT_SCRIPT);
}

void CsoundDistrhoUI::setup_native_container() {
    if (webview == nullptr) {
        return;
    }

#if defined(DISTRHO_OS_MAC)
    using namespace choc::objc;
    CHOC_AUTORELEASE_BEGIN

    id web_view = reinterpret_cast<id>(webview->getViewHandle());
    if (web_view == nullptr) {
        return;
    }

    struct CGRectLocal {
        double x, y, w, h;
    };
    CGRectLocal frame{0.0, 0.0, static_cast<double>(getWidth()), static_cast<double>(getHeight())};
    call<void>(web_view, "setFrame:", frame);
    // NSViewWidthSizable (2) | NSViewHeightSizable (16) = 18
    call<void>(web_view, "setAutoresizingMask:", static_cast<unsigned long>(18));

    native_container = web_view;
    native_window_handle = reinterpret_cast<uintptr_t>(web_view);

    if (isEmbed()) {
        id parent_view = reinterpret_cast<id>(getParentWindowHandle());
        if (parent_view != nullptr) {
            call<void>(parent_view, "addSubview:", web_view);
        }
    } else {
        id app = getSharedNSApplication();
        if (isStandalone()) {
            call<void>(app, "setActivationPolicy:", static_cast<long>(0)); // Regular
            call<void>(app, "activateIgnoringOtherApps:", static_cast<BOOL>(1));
        }

        unsigned long style_mask = (1u << 0) | (1u << 1) | (1u << 2); // Titled | Closable | Miniaturizable
        if (plugin_info->ui.resizable) {
            style_mask |= (1u << 3); // Resizable
        }

        id win = call<id>(callClass<id>("NSWindow", "alloc"), "initWithContentRect:styleMask:backing:defer:", frame,
                          style_mask,
                          static_cast<unsigned long>(2), // NSBackingStoreBuffered
                          static_cast<BOOL>(0));
        if (win != nullptr) {
            call<void>(win, "setTitle:", getNSString(getTitle()));
            call<void>(win, "setContentView:", web_view);
            call<void>(win, "setIsVisible:", static_cast<BOOL>(0));
            native_ns_window = win;
        }
    }

    CHOC_AUTORELEASE_END
#elif defined(DISTRHO_OS_WINDOWS)
    WNDCLASSA wc{};
    wc.style = CS_OWNDC;
    wc.lpfnWndProc = win32_host_wnd_proc;
    wc.hInstance = GetModuleHandleA(nullptr);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = WIN32_UI_CLASS_NAME;
    RegisterClassA(&wc);

    const DWORD style = isEmbed() ? (WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN)
                                  : (WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN |
                                     (plugin_info->ui.resizable ? WS_THICKFRAME : 0));

    RECT rect{0, 0, static_cast<LONG>(getWidth()), static_cast<LONG>(getHeight())};
    AdjustWindowRectEx(&rect, style, FALSE, 0);

    HWND host_hwnd =
        CreateWindowExA(0, WIN32_UI_CLASS_NAME, getTitle(), style, CW_USEDEFAULT, CW_USEDEFAULT, rect.right - rect.left,
                        rect.bottom - rect.top, isEmbed() ? reinterpret_cast<HWND>(getParentWindowHandle()) : nullptr,
                        nullptr, wc.hInstance, nullptr);
    if (host_hwnd != nullptr) {
        SetWindowLongPtr(host_hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
        native_container = host_hwnd;
        native_window_handle = reinterpret_cast<uintptr_t>(host_hwnd);

        HWND web_hwnd = reinterpret_cast<HWND>(webview->getViewHandle());
        if (web_hwnd != nullptr) {
            SetParent(web_hwnd, host_hwnd);
            LONG_PTR web_style = GetWindowLongPtr(web_hwnd, GWL_STYLE);
            web_style = (web_style & ~WS_POPUP) | WS_CHILD | WS_VISIBLE;
            SetWindowLongPtr(web_hwnd, GWL_STYLE, web_style);
            MoveWindow(web_hwnd, 0, 0, static_cast<int>(getWidth()), static_cast<int>(getHeight()), TRUE);
        }
    }
#else
    if (!gtk_init_check(nullptr, nullptr)) {
        return;
    }

    GtkWidget *web_widget = GTK_WIDGET(webview->getViewHandle());
    if (web_widget == nullptr) {
        return;
    }

    if (WebKitSettings *settings = webkit_web_view_get_settings(WEBKIT_WEB_VIEW(web_widget))) {
        webkit_settings_set_hardware_acceleration_policy(settings, WEBKIT_HARDWARE_ACCELERATION_POLICY_NEVER);
    }

    GtkWidget *container = nullptr;
    if (isEmbed()) {
        const uint32_t width = getWidth();
        const uint32_t height = getHeight();
        last_embed_width = width;
        last_embed_height = height;

        // Create a GtkPlug(0) (not bound to a GtkSocket so GTK hosts like jalv.gtk3/Ardour
        // never reject it, and not a GTK_WINDOW_TOPLEVEL so Mutter never stalls it on
        // _NET_WM_SYNC_REQUEST) and host it inside our own XEmbed socket X11 window.
        container = gtk_plug_new(0);
        if (GdkScreen *screen = gtk_widget_get_screen(container)) {
            if (GdkVisual *visual = gdk_screen_get_system_visual(screen)) {
                gtk_widget_set_visual(container, visual);
            }
        }
        gtk_widget_set_size_request(container, static_cast<gint>(width), static_cast<gint>(height));
        gtk_container_add(GTK_CONTAINER(container), web_widget);
        gtk_widget_show_all(container);

        GdkWindow *plug_gdk_win = gtk_widget_get_window(container);
        if (plug_gdk_win != nullptr) {
            GdkDisplay *gdk_dpy = gdk_window_get_display(plug_gdk_win);
            Display *dpy = GDK_DISPLAY_XDISPLAY(gdk_dpy);
            const ::Window plug_xid = gtk_plug_get_id(GTK_PLUG(container));
            const ::Window parent_xid = static_cast<::Window>(getParentWindowHandle());

            ::Window host_win = 0;
            if (parent_xid != 0) {
                host_win = XCreateSimpleWindow(dpy, parent_xid, 0, 0, width, height, 0, 0, 0);
            } else {
                host_win = XCreateSimpleWindow(dpy, DefaultRootWindow(dpy), 0, 0, width, height, 0, 0, 0);
            }

            XSizeHints hints{};
            hints.flags = PSize | PBaseSize | PMinSize;
            hints.width = static_cast<int>(width);
            hints.height = static_cast<int>(height);
            hints.base_width = static_cast<int>(width);
            hints.base_height = static_cast<int>(height);
            hints.min_width = 100;
            hints.min_height = 80;
            XSetWMNormalHints(dpy, host_win, &hints);

            if (parent_xid != 0) {
                ::Window root = 0;
                int px = 0, py = 0;
                unsigned int pw = 0, ph = 0, pborder = 0, pdepth = 0;
                if (XGetGeometry(dpy, parent_xid, &root, &px, &py, &pw, &ph, &pborder, &pdepth)) {
                    last_embed_width = pw;
                    last_embed_height = ph;
                }
            }

            XReparentWindow(dpy, plug_xid, host_win, 0, 0);
            XResizeWindow(dpy, plug_xid, width, height);
            XMapWindow(dpy, plug_xid);
            XMapWindow(dpy, host_win);

            // Complete the XEmbed handshake so GtkPlug maps, activates, and paints its WebView.
            const Atom xembed_atom = XInternAtom(dpy, "_XEMBED", False);
            auto send_xembed = [&](long message, long detail, long data1, long data2) {
                XEvent ev{};
                ev.xclient.type = ClientMessage;
                ev.xclient.window = plug_xid;
                ev.xclient.message_type = xembed_atom;
                ev.xclient.format = 32;
                ev.xclient.data.l[0] = CurrentTime;
                ev.xclient.data.l[1] = message;
                ev.xclient.data.l[2] = detail;
                ev.xclient.data.l[3] = data1;
                ev.xclient.data.l[4] = data2;
                XSendEvent(dpy, plug_xid, False, NoEventMask, &ev);
            };

            send_xembed(0 /* XEMBED_EMBEDDED_NOTIFY */, 0, static_cast<long>(host_win), 0);
            send_xembed(1 /* XEMBED_WINDOW_ACTIVATE */, 0, 0, 0);
            send_xembed(4 /* XEMBED_FOCUS_IN */, 0 /* XEMBED_FOCUS_CURRENT */, 0, 0);
            XSync(dpy, False);

            embed_socket_xid = static_cast<uintptr_t>(host_win);
            embed_plug_xid = static_cast<uintptr_t>(plug_xid);
            native_window_handle = embed_socket_xid;
        }
    } else {
        container = gtk_window_new(GTK_WINDOW_TOPLEVEL);
        gtk_window_set_title(GTK_WINDOW(container), plugin_info->name.c_str());
        gtk_window_set_default_size(GTK_WINDOW(container), static_cast<gint>(getWidth()),
                                    static_cast<gint>(getHeight()));
        gtk_window_set_resizable(GTK_WINDOW(container), plugin_info->ui.resizable ? TRUE : FALSE);
        gtk_container_add(GTK_CONTAINER(container), web_widget);

        g_signal_connect(G_OBJECT(container), "delete-event",
                         G_CALLBACK(+[](GtkWidget *, GdkEvent *, gpointer user_data) -> gboolean {
                             auto *ui = static_cast<CsoundDistrhoUI *>(user_data);
                             if (ui != nullptr) {
                                 ui->close();
                             }
                             return TRUE;
                         }),
                         this);
    }

    native_container = container;
#endif
}

void CsoundDistrhoUI::destroy_native_container() {
#if defined(DISTRHO_OS_MAC)
    using namespace choc::objc;
    CHOC_AUTORELEASE_BEGIN
    if (native_container != nullptr) {
        call<void>(reinterpret_cast<id>(native_container), "removeFromSuperview");
        native_container = nullptr;
    }
    if (native_ns_window != nullptr) {
        call<void>(reinterpret_cast<id>(native_ns_window), "close");
        call<void>(reinterpret_cast<id>(native_ns_window), "release");
        native_ns_window = nullptr;
    }
    CHOC_AUTORELEASE_END
#elif defined(DISTRHO_OS_WINDOWS)
    if (webview != nullptr && webview->getViewHandle() != nullptr) {
        SetParent(reinterpret_cast<HWND>(webview->getViewHandle()), nullptr);
    }
    if (native_container != nullptr) {
        DestroyWindow(reinterpret_cast<HWND>(native_container));
        native_container = nullptr;
    }
#else
    if (native_container != nullptr) {
        GtkWidget *container = GTK_WIDGET(native_container);
        GdkDisplay *gdk_dpy = gtk_widget_get_display(container);
        if (webview != nullptr && webview->getViewHandle() != nullptr) {
            GtkWidget *web_widget = GTK_WIDGET(webview->getViewHandle());
            if (gtk_widget_get_parent(web_widget) == container) {
                gtk_container_remove(GTK_CONTAINER(container), web_widget);
            }
        }
        gtk_widget_destroy(container);
        native_container = nullptr;

        if (embed_socket_xid != 0 && gdk_dpy != nullptr) {
            gdk_x11_display_error_trap_push(gdk_dpy);
            Display *dpy = GDK_DISPLAY_XDISPLAY(gdk_dpy);
            XDestroyWindow(dpy, static_cast<::Window>(embed_socket_xid));
            XSync(dpy, False);
            gdk_x11_display_error_trap_pop_ignored(gdk_dpy);
        }
        embed_socket_xid = 0;
        embed_plug_xid = 0;
    }
#endif
    native_window_handle = 0;
}

void CsoundDistrhoUI::programLoaded(uint32_t index) {
    current_program = index;

    if (webview_ready && webview != nullptr) {
        char js[128];
        std::snprintf(js, sizeof(js), "window.csoundDistrho && window.csoundDistrho._emitProgramLoaded(%u);", index);
        webview->evaluateJavascript(js);
    }
}

std::vector<uint8_t> CsoundDistrhoUI::get_active_midi_notes() const {
    std::vector<uint8_t> notes;
    for (uint32_t chunk = 0; chunk < MIDI_NOTE_MASK_PARAM_COUNT; ++chunk) {
        const uint32_t mask = midi_note_masks[chunk];
        if (mask == 0) {
            continue;
        }
        const uint32_t base = chunk * MIDI_NOTE_MASK_BITS_PER_PARAM;
        for (uint32_t bit = 0; bit < MIDI_NOTE_MASK_BITS_PER_PARAM; ++bit) {
            if ((mask & (1u << bit)) != 0) {
                const uint32_t note = base + bit;
                if (note < 128) {
                    notes.push_back(static_cast<uint8_t>(note));
                }
            }
        }
    }
    return notes;
}

void CsoundDistrhoUI::emit_active_midi_notes() {
    if (!webview_ready || webview == nullptr) {
        return;
    }

    auto notes = get_active_midi_notes();
    std::ostringstream js;
    js << "window.csoundDistrho && window.csoundDistrho._emitMidiNotesChanged([";
    for (size_t i = 0; i < notes.size(); ++i) {
        if (i > 0) {
            js << ",";
        }
        js << static_cast<unsigned>(notes[i]);
    }
    js << "]);";
    webview->evaluateJavascript(js.str());
}

void CsoundDistrhoUI::parameterChanged(uint32_t index, float value) {
    if (index >= parameter_values.size()) {
        const uint32_t midi_idx = index - static_cast<uint32_t>(parameter_values.size());
        if (midi_idx < MIDI_NOTE_MASK_PARAM_COUNT) {
            const uint32_t mask = static_cast<uint32_t>(std::max(0L, std::lround(value)));
            if (midi_note_masks[midi_idx] != mask) {
                midi_note_masks[midi_idx] = mask;
                emit_active_midi_notes();
            }
        }
        return;
    }

    parameter_values[index] = value;

    if (webview_ready && webview != nullptr) {
        std::string symbol;
        if (index < plugin_info->parameters.size()) {
            symbol = escape_js_string(plugin_info->parameters[index].symbol);
        }

        std::ostringstream js;
        js << "window.csoundDistrho && window.csoundDistrho._emitParameterChanged(" << index << ",\"" << symbol << "\","
           << value << ");";
        webview->evaluateJavascript(js.str());
    }
}

void CsoundDistrhoUI::stateChanged(const char *key, const char *value) {
    if (key == nullptr) {
        return;
    }

    const std::string k(key);
    const std::string v(value != nullptr ? value : "");
    state_values[k] = v;

    if (webview_ready && webview != nullptr) {
        std::ostringstream js;
        js << "window.csoundDistrho && window.csoundDistrho._emitStateChanged(\"" << escape_js_string(k) << "\",\""
           << escape_js_string(v) << "\");";
        webview->evaluateJavascript(js.str());
    }
}

uintptr_t CsoundDistrhoUI::getNativeWindowHandle() const noexcept {
    return native_window_handle;
}

void CsoundDistrhoUI::focus() {
#if defined(DISTRHO_OS_MAC)
    using namespace choc::objc;
    CHOC_AUTORELEASE_BEGIN
    if (native_ns_window != nullptr) {
        id win = reinterpret_cast<id>(native_ns_window);
        call<void>(win, "orderFrontRegardless");
        call<void>(win, "makeKeyWindow");
    }
    CHOC_AUTORELEASE_END
#elif defined(DISTRHO_OS_WINDOWS)
    if (native_container != nullptr) {
        HWND hwnd = reinterpret_cast<HWND>(native_container);
        SetForegroundWindow(hwnd);
        SetFocus(hwnd);
    }
#else
    if (native_container != nullptr && !isEmbed()) {
        gtk_window_present(GTK_WINDOW(native_container));
    }
#endif
}

void CsoundDistrhoUI::sizeChanged(uint width, uint height) {
    UI::sizeChanged(width, height);

#if defined(DISTRHO_OS_MAC)
    using namespace choc::objc;
    CHOC_AUTORELEASE_BEGIN
    if (native_container != nullptr) {
        struct CGRectLocal {
            double x, y, w, h;
        };
        CGRectLocal frame{0.0, 0.0, static_cast<double>(width), static_cast<double>(height)};
        call<void>(reinterpret_cast<id>(native_container), "setFrame:", frame);
    }
    CHOC_AUTORELEASE_END
#elif defined(DISTRHO_OS_WINDOWS)
    if (native_container != nullptr) {
        HWND hwnd = reinterpret_cast<HWND>(native_container);
        SetWindowPos(hwnd, HWND_TOP, 0, 0, static_cast<int>(width), static_cast<int>(height),
                     SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOOWNERZORDER | SWP_NOZORDER);
        if (webview != nullptr && webview->getViewHandle() != nullptr) {
            MoveWindow(reinterpret_cast<HWND>(webview->getViewHandle()), 0, 0, static_cast<int>(width),
                       static_cast<int>(height), TRUE);
        }
    }
#else
    if (native_container != nullptr) {
        GtkWidget *container = GTK_WIDGET(native_container);
        if (isEmbed()) {
            last_embed_width = width;
            last_embed_height = height;
            if (GdkWindow *gdk_win = gtk_widget_get_window(container)) {
                Display *dpy = GDK_DISPLAY_XDISPLAY(gdk_window_get_display(gdk_win));
                if (embed_socket_xid != 0) {
                    XResizeWindow(dpy, static_cast<::Window>(embed_socket_xid), width, height);
                }
                if (embed_plug_xid != 0) {
                    XResizeWindow(dpy, static_cast<::Window>(embed_plug_xid), width, height);
                }
                XFlush(dpy);
            }
        } else {
            gtk_widget_set_size_request(container, static_cast<gint>(width), static_cast<gint>(height));
            gtk_window_resize(GTK_WINDOW(container), static_cast<gint>(width), static_cast<gint>(height));
        }
    }
#endif
}

void CsoundDistrhoUI::titleChanged(const char *title) {
    if (title == nullptr) {
        return;
    }

#if defined(DISTRHO_OS_MAC)
    using namespace choc::objc;
    CHOC_AUTORELEASE_BEGIN
    if (native_ns_window != nullptr) {
        call<void>(reinterpret_cast<id>(native_ns_window), "setTitle:", getNSString(title));
    }
    CHOC_AUTORELEASE_END
#elif defined(DISTRHO_OS_WINDOWS)
    if (native_container != nullptr && !isEmbed()) {
        SetWindowTextA(reinterpret_cast<HWND>(native_container), title);
    }
#else
    if (native_container != nullptr && !isEmbed()) {
        const char *safe_title =
            (title[0] != '\0' && g_utf8_validate(title, -1, nullptr)) ? title : plugin_info->name.c_str();
        gtk_window_set_title(GTK_WINDOW(native_container), safe_title);
    }
#endif
}

void CsoundDistrhoUI::visibilityChanged(bool visible) {
#if defined(DISTRHO_OS_MAC)
    using namespace choc::objc;
    CHOC_AUTORELEASE_BEGIN
    if (native_ns_window != nullptr) {
        id win = reinterpret_cast<id>(native_ns_window);
        call<void>(win, "setIsVisible:", static_cast<BOOL>(visible ? 1 : 0));
        if (visible) {
            call<void>(win, "makeKeyAndOrderFront:", win);
        }
    } else if (native_container != nullptr) {
        call<void>(reinterpret_cast<id>(native_container), "setHidden:", static_cast<BOOL>(visible ? 0 : 1));
    }
    CHOC_AUTORELEASE_END
#elif defined(DISTRHO_OS_WINDOWS)
    if (native_container != nullptr) {
        ShowWindow(reinterpret_cast<HWND>(native_container), visible ? SW_SHOWNORMAL : SW_HIDE);
    }
#else
    if (native_container != nullptr) {
        if (visible) {
            gtk_widget_show_all(GTK_WIDGET(native_container));
        } else {
            gtk_widget_hide(GTK_WIDGET(native_container));
        }
    }
#endif
}

void CsoundDistrhoUI::uiIdle() {
#if defined(DISTRHO_OS_MAC)
    if (!isEmbed()) {
        using namespace choc::objc;
        CHOC_AUTORELEASE_BEGIN
        id app = getSharedNSApplication();
        id date = callClass<id>("NSDate", "distantPast");
        id mode = getNSString("kCFRunLoopDefaultMode");
        for (;;) {
            id event =
                call<id>(app, "nextEventMatchingMask:untilDate:inMode:dequeue:", static_cast<unsigned long long>(~0ULL),
                         date, mode, static_cast<BOOL>(1));
            if (event == nullptr) {
                break;
            }
            call<void>(app, "sendEvent:", event);
        }
        CHOC_AUTORELEASE_END
    }
#elif defined(DISTRHO_OS_WINDOWS)
    if (!isEmbed() && native_container != nullptr) {
        MSG msg;
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
    }
#else
    if (isEmbed() && native_container != nullptr && embed_socket_xid != 0 && embed_plug_xid != 0) {
        GtkWidget *container = GTK_WIDGET(native_container);
        GdkWindow *gdk_win = gtk_widget_get_window(container);
        if (gdk_win != nullptr) {
            const ::Window parent_xid = static_cast<::Window>(getParentWindowHandle());
            if (parent_xid != 0) {
                GdkDisplay *gdk_dpy = gdk_window_get_display(gdk_win);
                Display *dpy = GDK_DISPLAY_XDISPLAY(gdk_dpy);
                gdk_x11_display_error_trap_push(gdk_dpy);
                ::Window root = 0;
                int x = 0, y = 0;
                unsigned int w = 0, h = 0, border = 0, depth = 0;
                const int ok = XGetGeometry(dpy, parent_xid, &root, &x, &y, &w, &h, &border, &depth);
                if (ok != 0 && w > 1 && h > 1 && (w != last_embed_width || h != last_embed_height)) {
                    last_embed_width = w;
                    last_embed_height = h;
                    XResizeWindow(dpy, static_cast<::Window>(embed_socket_xid), w, h);
                    XResizeWindow(dpy, static_cast<::Window>(embed_plug_xid), w, h);
                    XFlush(dpy);
                }
                gdk_x11_display_error_trap_pop_ignored(gdk_dpy);
            }
        }
    }
    while (gtk_events_pending()) {
        gtk_main_iteration_do(FALSE);
    }
#endif
}

UI *createUI() {
    return new CsoundDistrhoUI();
}

END_NAMESPACE_DISTRHO
