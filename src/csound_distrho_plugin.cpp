#include "csound_distrho_plugin.h"
#include "DistrhoDetails.hpp"
#include "csound_distrho_plugin_info.h"
#include "csound_distrho_resources.h"
#include "csound_distrho_utils.h"
#include "godot_distrho_dynamic_info.h"

#include <csdl.h>
#include <csound_files.h>
#undef Str

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <io.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

START_NAMESPACE_DISTRHO

static const char *DEFAULT_CSD = R"(<CsoundSynthesizer>
<CsOptions>
-+rtmidi=NULL -M0 -Q0 -n -d
</CsOptions>
<CsInstruments>
sr = 44100
ksmps = 32
nchnls = 2
nchnls_i = 2
0dbfs = 1

massign 0, 1

instr 1
    iFreq cpsmidi
    iAmp ampmidi 0.25
    kVol chnget "V"
    aEnv madsr 0.01, 0.1, 0.7, 0.2
    aSig oscili iAmp * aEnv * kVol, iFreq
    outs aSig, aSig
endin

instr 99
    kVol chnget "V"
    aInL, aInR ins
    outs aInL * kVol, aInR * kVol
endin

</CsInstruments>
<CsScore>
i99 0 z
</CsScore>
</CsoundSynthesizer>
)";

CsoundDistrhoPlugin::CsoundDistrhoPlugin(CsoundDistrhoPluginState *p_state, uint32_t parameterCount,
                                         uint32_t programCount, uint32_t stateCount)
    : Plugin(parameterCount, programCount, stateCount) {
    state = p_state;
    current_sample_rate = getSampleRate();
    midi_in_queue.reserve(4096);
    midi_out_queue.reserve(256);
}

CsoundDistrhoPlugin::~CsoundDistrhoPlugin() {
    cleanup_csound();

    if (state != nullptr) {
        delete state;
        state = nullptr;
    }
}

int32_t CsoundDistrhoPlugin::open_midi_in_callback(CSOUND *p_csound, void **userData, const char *devName) {
    (void)devName;
    *userData = csoundGetHostData(p_csound);
    return 0;
}

int32_t CsoundDistrhoPlugin::read_midi_data_callback(CSOUND *p_csound, void *userData, unsigned char *mbuf,
                                                     int nbytes) {
    (void)p_csound;
    auto *plugin = static_cast<CsoundDistrhoPlugin *>(userData);
    if (plugin == nullptr || mbuf == nullptr || nbytes <= 0) {
        return 0;
    }

    const size_t available = plugin->midi_in_queue.size() - plugin->midi_in_read_pos;
    if (available == 0) {
        return 0;
    }

    const size_t to_copy = std::min(available, static_cast<size_t>(nbytes));
    std::memcpy(mbuf, plugin->midi_in_queue.data() + plugin->midi_in_read_pos, to_copy);
    plugin->midi_in_read_pos += to_copy;

    if (plugin->midi_in_read_pos >= plugin->midi_in_queue.size()) {
        plugin->midi_in_queue.clear();
        plugin->midi_in_read_pos = 0;
    }

    return static_cast<int32_t>(to_copy);
}

int32_t CsoundDistrhoPlugin::close_midi_in_callback(CSOUND *p_csound, void *userData) {
    (void)p_csound;
    (void)userData;
    return 0;
}

int32_t CsoundDistrhoPlugin::open_midi_out_callback(CSOUND *p_csound, void **userData, const char *devName) {
    (void)devName;
    *userData = csoundGetHostData(p_csound);
    return 0;
}

int32_t CsoundDistrhoPlugin::write_midi_data_callback(CSOUND *p_csound, void *userData, const unsigned char *mbuf,
                                                      int nbytes) {
    (void)p_csound;
    auto *plugin = static_cast<CsoundDistrhoPlugin *>(userData);
    if (plugin == nullptr || mbuf == nullptr || nbytes <= 0) {
        return 0;
    }

    if (nbytes <= static_cast<int>(MidiEvent::kDataSize)) {
        MidiEvent ev{};
        ev.frame = 0;
        ev.size = static_cast<uint32_t>(nbytes);
        std::memcpy(ev.data, mbuf, static_cast<size_t>(nbytes));
        plugin->midi_out_queue.push_back(ev);
    }

    return nbytes;
}

int32_t CsoundDistrhoPlugin::close_midi_out_callback(CSOUND *p_csound, void *userData) {
    (void)p_csound;
    (void)userData;
    return 0;
}

FILE *CsoundDistrhoPlugin::open_file_callback(CSOUND *p_csound, const char *filename, const char *mode) {
    (void)p_csound;
    if (filename == nullptr || filename[0] == '\0') {
        return nullptr;
    }

    if (mode != nullptr &&
        (std::strchr(mode, 'w') != nullptr || std::strchr(mode, 'a') != nullptr || std::strchr(mode, '+') != nullptr)) {
        return nullptr;
    }

    auto &resources = ResourceManager::get_instance();
    if (auto bytes = resources.read_from_provider(filename)) {
        return ResourceManager::open_memory_file(*bytes);
    }

    const std::string disk_path = resources.resolve_on_disk(filename);
    if (!disk_path.empty()) {
        return std::fopen(disk_path.c_str(), mode != nullptr ? mode : "rb");
    }

    return nullptr;
}

void *CsoundDistrhoPlugin::open_sound_file_callback(CSOUND *p_csound, const char *filename, int32_t mode,
                                                    void *userdata) {
    if (p_csound == nullptr || filename == nullptr || filename[0] == '\0' || userdata == nullptr) {
        return nullptr;
    }

    // Only intercept read opens (libsndfile SFM_READ = 0x10; Csound fallback SFM_READ = 0).
    if (mode != 0x10 && mode != 0) {
        return nullptr;
    }

    auto *sfinfo = static_cast<SFLIB_INFO *>(userdata);
    auto &resources = ResourceManager::get_instance();

    if (auto bytes = resources.read_from_provider(filename)) {
        const int fd = ResourceManager::open_memory_fd(*bytes);
        if (fd < 0) {
            return nullptr;
        }
        void *sf = p_csound->SndfileOpenFd(p_csound, fd, mode, sfinfo, 1);
        if (sf == nullptr) {
#if defined(_WIN32)
            _close(fd);
#else
            close(fd);
#endif
        }
        return sf;
    }

    const std::string disk_path = resources.resolve_on_disk(filename);
    if (!disk_path.empty()) {
        return p_csound->SndfileOpen(p_csound, disk_path.c_str(), mode, sfinfo);
    }

    return nullptr;
}

void CsoundDistrhoPlugin::push_midi_in(const MidiEvent &event) {
    const uint8_t *bytes = event.size > MidiEvent::kDataSize ? event.dataExt : event.data;
    if (bytes == nullptr || event.size == 0) {
        return;
    }
    midi_in_queue.insert(midi_in_queue.end(), bytes, bytes + event.size);
}

void CsoundDistrhoPlugin::track_midi_note_event(const MidiEvent &event) {
    const uint8_t *bytes = event.size > MidiEvent::kDataSize ? event.dataExt : event.data;
    if (bytes == nullptr || event.size < 2) {
        return;
    }

    const uint8_t status = bytes[0] & 0xF0;
    if (status == 0x90 && event.size >= 3) {
        const uint8_t note = bytes[1] & 0x7F;
        const uint8_t vel = bytes[2] & 0x7F;
        if (vel > 0) {
            if (note < 64) {
                active_notes_lo.fetch_or(uint64_t(1) << note, std::memory_order_relaxed);
            } else {
                active_notes_hi.fetch_or(uint64_t(1) << (note - 64), std::memory_order_relaxed);
            }
        } else {
            if (note < 64) {
                active_notes_lo.fetch_and(~(uint64_t(1) << note), std::memory_order_relaxed);
            } else {
                active_notes_hi.fetch_and(~(uint64_t(1) << (note - 64)), std::memory_order_relaxed);
            }
        }
    } else if (status == 0x80) {
        const uint8_t note = bytes[1] & 0x7F;
        if (note < 64) {
            active_notes_lo.fetch_and(~(uint64_t(1) << note), std::memory_order_relaxed);
        } else {
            active_notes_hi.fetch_and(~(uint64_t(1) << (note - 64)), std::memory_order_relaxed);
        }
    } else if (status == 0xB0) {
        const uint8_t cc = bytes[1] & 0x7F;
        if (cc == 120 || cc == 123) {
            active_notes_lo.store(0, std::memory_order_relaxed);
            active_notes_hi.store(0, std::memory_order_relaxed);
        }
    }
}

void CsoundDistrhoPlugin::init_csound(double sample_rate) {
#if defined(_WIN32)
    static std::once_flag csound_dll_flag;
    std::call_once(csound_dll_flag, []() {
        const std::string dll_path = CsoundDistrhoUtils::get_full_path("csound7_64.dll");
        if (!dll_path.empty()) {
            LoadLibraryExA(dll_path.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
        }
    });
#endif

    std::lock_guard<std::mutex> lock(csound_mutex);

    csound_ready = false;
    ksmps_pos = 0;
    midi_in_queue.clear();
    midi_in_read_pos = 0;
    midi_out_queue.clear();

    csound = std::make_unique<Csound>();
    csound->SetDebug(0);
    csound->SetHostData(this);
    csound->SetHostAudioIO();
    csound->SetHostMIDIIO();

    csound->SetExternalMidiInOpenCallback(open_midi_in_callback);
    csound->SetExternalMidiReadCallback(read_midi_data_callback);
    csound->SetExternalMidiInCloseCallback(close_midi_in_callback);
    csound->SetExternalMidiOutOpenCallback(open_midi_out_callback);
    csound->SetExternalMidiWriteCallback(write_midi_data_callback);
    csound->SetExternalMidiOutCloseCallback(close_midi_out_callback);

    csoundSetOpenFileCallback(csound->GetCsound(), open_file_callback);
    csoundSetOpenSoundFileCallback(csound->GetCsound(), open_sound_file_callback);

    csound->SetOption("-n");
    csound->SetOption("-d");
    csound->SetOption("-+rtmidi=NULL");
    csound->SetOption("-M0");
    csound->SetOption("-Q0");
    csound->SetOption("-m16");

    if (sample_rate > 0.0) {
        char sr_opt[64];
        std::snprintf(sr_opt, sizeof(sr_opt), "--sample-rate=%d", static_cast<int>(std::lround(sample_rate)));
        csound->SetOption(sr_opt);
    }

    int compile_result = CSOUND_ERROR;
    if (!state->csd.empty()) {
        if (ResourceManager::get_instance().exists(state->csd)) {
            compile_result = csound->CompileCSD(state->csd.c_str(), 0, 0);
        }
    }

    if (compile_result != CSOUND_SUCCESS) {
        compile_result = csound->CompileCSD(DEFAULT_CSD, 1, 0);
    }

    if (compile_result != CSOUND_SUCCESS || csound->Start() != CSOUND_SUCCESS) {
        std::fprintf(stderr, "csound-distrho: failed to compile/start Csound\n");
        csound.reset();
        return;
    }

    ksmps = std::max(1, static_cast<int>(csound->GetKsmps()));
    csound_in_channels = std::max(0, static_cast<int>(csound->GetChannels(1)));
    csound_out_channels = std::max(0, static_cast<int>(csound->GetChannels(0)));
    csound_0dbfs = csound->Get0dBFS();
    if (csound_0dbfs <= 0.0) {
        csound_0dbfs = 1.0;
    }

    for (size_t i = 0; i < state->parameters.size(); ++i) {
        if (!state->parameters[i]->symbol.isEmpty()) {
            csound->SetControlChannel(state->parameters[i]->symbol.buffer(), state->parameter_values[i]);
        }
    }

    for (size_t i = 0; i < state->state_values.size(); ++i) {
        if (!state->state_values[i]->key.isEmpty()) {
            csound->SetStringChannel(state->state_values[i]->key.buffer(), state->current_state_values[i].c_str());
        }
    }

    current_sample_rate = sample_rate;
    csound_ready = true;
}

void CsoundDistrhoPlugin::cleanup_csound() {
    std::lock_guard<std::mutex> lock(csound_mutex);
    csound_ready = false;
    csound.reset();
    midi_in_queue.clear();
    midi_in_read_pos = 0;
    midi_out_queue.clear();
    ksmps_pos = 0;
}

const char *CsoundDistrhoPlugin::getName() const {
    return state->name.c_str();
}

const char *CsoundDistrhoPlugin::getLabel() const {
    return state->label.c_str();
}

const char *CsoundDistrhoPlugin::getDescription() const {
    return state->description.c_str();
}

const char *CsoundDistrhoPlugin::getMaker() const {
    return state->maker.c_str();
}

const char *CsoundDistrhoPlugin::getHomePage() const {
    return state->home_page.c_str();
}

const char *CsoundDistrhoPlugin::getLicense() const {
    return state->license.c_str();
}

uint32_t CsoundDistrhoPlugin::getVersion() const {
    return state->version;
}

int64_t CsoundDistrhoPlugin::getUniqueId() const {
    return state->unique_id;
}

void CsoundDistrhoPlugin::initProgramName(uint32_t index, String &programName) {
    if (index < state->programs.size()) {
        programName = state->programs[index];
    }
}

void CsoundDistrhoPlugin::loadProgram(uint32_t index) {
    (void)index;
}

void CsoundDistrhoPlugin::initAudioPort(const bool input, const uint32_t index, AudioPort &port) {
    if (input) {
        if (index < state->input_ports.size() && !state->input_ports[index]->name.isEmpty()) {
            port = *state->input_ports[index];
            return;
        }
    } else {
        if (index < state->output_ports.size() && !state->output_ports[index]->name.isEmpty()) {
            port = *state->output_ports[index];
            return;
        }
    }

    Plugin::initAudioPort(input, index, port);
}

void CsoundDistrhoPlugin::initParameter(const uint32_t index, Parameter &parameter) {
    if (index < state->parameters.size()) {
        parameter = *state->parameters[index];
        return;
    }

    const uint32_t midi_idx = index - static_cast<uint32_t>(state->parameters.size());
    if (midi_idx < MIDI_NOTE_MASK_PARAM_COUNT) {
        char name_buf[32];
        char sym_buf[32];
        std::snprintf(name_buf, sizeof(name_buf), "Active MIDI Notes %u", midi_idx);
        std::snprintf(sym_buf, sizeof(sym_buf), "_midi_notes_%u", midi_idx);
        parameter.hints = kParameterIsOutput | kParameterIsInteger;
        parameter.name = name_buf;
        parameter.symbol = sym_buf;
        parameter.ranges.def = 0.0f;
        parameter.ranges.min = 0.0f;
        parameter.ranges.max = static_cast<float>((1u << MIDI_NOTE_MASK_BITS_PER_PARAM) - 1u);
    }
}

float CsoundDistrhoPlugin::getParameterValue(const uint32_t index) const {
    if (index < state->parameter_values.size()) {
        return state->parameter_values[index];
    }

    const uint32_t midi_idx = index - static_cast<uint32_t>(state->parameters.size());
    if (midi_idx < MIDI_NOTE_MASK_PARAM_COUNT) {
        const uint64_t lo = active_notes_lo.load(std::memory_order_relaxed);
        const uint64_t hi = active_notes_hi.load(std::memory_order_relaxed);
        const uint32_t start_note = midi_idx * MIDI_NOTE_MASK_BITS_PER_PARAM;
        uint32_t mask = 0;
        for (uint32_t bit = 0; bit < MIDI_NOTE_MASK_BITS_PER_PARAM; ++bit) {
            const uint32_t note = start_note + bit;
            if (note >= 128) {
                break;
            }
            const bool active = note < 64 ? ((lo >> note) & 1ULL) != 0 : ((hi >> (note - 64)) & 1ULL) != 0;
            if (active) {
                mask |= (1u << bit);
            }
        }
        return static_cast<float>(mask);
    }

    return 0.0f;
}

void CsoundDistrhoPlugin::setParameterValue(const uint32_t index, const float value) {
    if (index < state->parameter_values.size()) {
        state->parameter_values[index] = value;

        std::lock_guard<std::mutex> lock(csound_mutex);
        if (csound_ready && csound != nullptr && !state->parameters[index]->symbol.isEmpty()) {
            csound->SetControlChannel(state->parameters[index]->symbol.buffer(), value);
        }
    }
}

void CsoundDistrhoPlugin::activate() {
    init_csound(getSampleRate());
}

void CsoundDistrhoPlugin::deactivate() {
    active_notes_lo.store(0, std::memory_order_relaxed);
    active_notes_hi.store(0, std::memory_order_relaxed);
    cleanup_csound();
}

void CsoundDistrhoPlugin::sampleRateChanged(double newSampleRate) {
    current_sample_rate = newSampleRate;
    if (csound_ready) {
        init_csound(newSampleRate);
    }
}

String CsoundDistrhoPlugin::getState(const char *key) const {
    auto it = state->state_lookup.find(key);
    if (it != state->state_lookup.end()) {
        return String(state->current_state_values[it->second].c_str());
    }
    return String("");
}

void CsoundDistrhoPlugin::setState(const char *key, const char *value) {
    auto it = state->state_lookup.find(key);
    if (it != state->state_lookup.end()) {
        state->current_state_values[it->second] = value != nullptr ? value : "";

        std::lock_guard<std::mutex> lock(csound_mutex);
        if (csound_ready && csound != nullptr && key != nullptr) {
            csound->SetStringChannel(key, state->current_state_values[it->second].c_str());
        }
    }
}

void CsoundDistrhoPlugin::initState(uint32_t p_index, State &p_state) {
    if (p_index < state->state_values.size()) {
        p_state.key = state->state_values[p_index]->key;
        p_state.defaultValue = state->state_values[p_index]->defaultValue;
    }
}

void CsoundDistrhoPlugin::run(const float **inputs, float **outputs, uint32_t numSamples, const MidiEvent *midiEvents,
                              uint32_t midiEventCount) {
    const int num_inputs = GodotDistrhoDynamicInfo::get_instance().get_number_inputs();
    const int num_outputs = GodotDistrhoDynamicInfo::get_instance().get_number_outputs();

    std::unique_lock<std::mutex> lock(csound_mutex, std::try_to_lock);
    if (!lock.owns_lock() || !csound_ready || csound == nullptr) {
        for (int ch = 0; ch < num_outputs; ++ch) {
            std::memset(outputs[ch], 0, sizeof(float) * numSamples);
        }
        return;
    }

    cs_float *spin = csound->GetSpin();
    const cs_float *spout = csound->GetSpout();
    const double inv_0dbfs = 1.0 / csound_0dbfs;
    uint32_t midi_idx = 0;

    for (uint32_t i = 0; i < numSamples; ++i) {
        if (spin != nullptr && csound_in_channels > 0) {
            for (int ch = 0; ch < csound_in_channels; ++ch) {
                const float sample =
                    (ch < num_inputs && inputs != nullptr && inputs[ch] != nullptr) ? inputs[ch][i] : 0.0f;
                spin[ksmps_pos * csound_in_channels + ch] = static_cast<cs_float>(sample * csound_0dbfs);
            }
        }

        if (spout != nullptr && csound_out_channels > 0) {
            for (int ch = 0; ch < num_outputs; ++ch) {
                if (ch < csound_out_channels) {
                    outputs[ch][i] = static_cast<float>(spout[ksmps_pos * csound_out_channels + ch] * inv_0dbfs);
                } else {
                    outputs[ch][i] = 0.0f;
                }
            }
        } else {
            for (int ch = 0; ch < num_outputs; ++ch) {
                outputs[ch][i] = 0.0f;
            }
        }

        ++ksmps_pos;
        if (ksmps_pos >= ksmps) {
            while (midi_idx < midiEventCount && midiEvents[midi_idx].frame <= i) {
                track_midi_note_event(midiEvents[midi_idx]);
                push_midi_in(midiEvents[midi_idx]);
                ++midi_idx;
            }

            if (csound->PerformKsmps() != 0) {
                csound->RewindScore();
            }

            for (auto &ev : midi_out_queue) {
                ev.frame = i;
                writeMidiEvent(ev);
            }
            midi_out_queue.clear();

            ksmps_pos = 0;
        }
    }

    while (midi_idx < midiEventCount) {
        track_midi_note_event(midiEvents[midi_idx]);
        push_midi_in(midiEvents[midi_idx]);
        ++midi_idx;
    }
}

Plugin *createPlugin() {
    DistrhoPluginInfo *plugin_info = new DistrhoPluginInfo();
    CsoundDistrhoPluginState *state = new CsoundDistrhoPluginState();

    plugin_info->load();

    uint32_t parameter_count = plugin_info->parameters.size();
    uint32_t program_count = plugin_info->programs.size();
    uint32_t state_count = plugin_info->state_values.size();

    state->name = plugin_info->name;
    state->label = plugin_info->label;
    state->description = plugin_info->description;
    state->maker = plugin_info->maker;
    state->home_page = plugin_info->homepage;
    state->license = plugin_info->license;
    state->csd = plugin_info->csd;
    state->version = plugin_info->get_version();
    state->unique_id = plugin_info->get_unique_id();

    state->parameters.reserve(parameter_count);
    state->parameter_values.reserve(parameter_count);

    for (size_t i = 0; i < parameter_count; ++i) {
        state->parameters.push_back(std::make_unique<Parameter>());
        plugin_info->get_parameter(i, *state->parameters[i]);
        state->parameter_values.push_back(state->parameters[i]->ranges.def);
    }

    state->input_ports.reserve(plugin_info->input_ports.size());

    for (size_t i = 0; i < plugin_info->input_ports.size(); ++i) {
        state->input_ports.push_back(std::make_unique<AudioPort>());
        plugin_info->get_input_port(i, *state->input_ports[i]);
    }

    state->output_ports.reserve(plugin_info->output_ports.size());

    for (size_t i = 0; i < plugin_info->output_ports.size(); ++i) {
        state->output_ports.push_back(std::make_unique<AudioPort>());
        plugin_info->get_output_port(i, *state->output_ports[i]);
    }

    state->state_values.reserve(state_count);
    state->current_state_values.reserve(state_count);

    int state_index = 0;

    for (const auto &state_value : plugin_info->state_values) {
        state->state_values.push_back(std::make_unique<State>());
        state->state_values[state_index]->key = state_value.first.c_str();
        state->state_values[state_index]->defaultValue = state_value.second.c_str();
        state->state_lookup[state_value.first] = state_index;
        state->current_state_values.push_back(state_value.second);
        state_index++;
    }

    for (const auto &program : plugin_info->programs) {
        state->programs.push_back(program);
    }

    CsoundDistrhoPlugin *const plugin = new CsoundDistrhoPlugin(state, parameter_count + 6, program_count, state_count);

    delete plugin_info;

    return plugin;
}

END_NAMESPACE_DISTRHO
