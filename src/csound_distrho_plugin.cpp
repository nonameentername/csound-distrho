#include "csound_distrho_plugin.h"
#include "DistrhoDetails.hpp"
#include "csound_distrho_plugin_info.h"
#include "godot_distrho_dynamic_info.h"

#include <cstring>

START_NAMESPACE_DISTRHO

CsoundDistrhoPlugin::CsoundDistrhoPlugin(CsoundDistrhoPluginState *p_state, uint32_t parameterCount,
                                         uint32_t programCount, uint32_t stateCount)
    : Plugin(parameterCount, programCount, stateCount) {
    state = p_state;
}

CsoundDistrhoPlugin::~CsoundDistrhoPlugin() {
    if (state != nullptr) {
        delete state;
        state = nullptr;
    }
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
    }
}

float CsoundDistrhoPlugin::getParameterValue(const uint32_t index) const {
    if (index < state->parameter_values.size()) {
        return state->parameter_values[index];
    }
    return 0.0f;
}

void CsoundDistrhoPlugin::setParameterValue(const uint32_t index, const float value) {
    if (index < state->parameter_values.size()) {
        state->parameter_values[index] = value;
    }
}

void CsoundDistrhoPlugin::activate() {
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
    (void)midiEvents;
    (void)midiEventCount;

    const int num_inputs = GodotDistrhoDynamicInfo::get_instance().get_number_inputs();
    const int num_outputs = GodotDistrhoDynamicInfo::get_instance().get_number_outputs();

    for (int ch = 0; ch < num_outputs; ++ch) {
        if (ch < num_inputs && inputs != nullptr && inputs[ch] != nullptr) {
            if (outputs[ch] != inputs[ch]) {
                std::memcpy(outputs[ch], inputs[ch], sizeof(float) * numSamples);
            }
        } else {
            std::memset(outputs[ch], 0, sizeof(float) * numSamples);
        }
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

    CsoundDistrhoPlugin *const plugin = new CsoundDistrhoPlugin(state, parameter_count, program_count, state_count);

    delete plugin_info;

    return plugin;
}

END_NAMESPACE_DISTRHO
