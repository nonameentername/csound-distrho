#ifndef CSOUND_DISTRHO_PLUGIN_INFO_H
#define CSOUND_DISTRHO_PLUGIN_INFO_H

#include "DistrhoPlugin.hpp"

#include <map>
#include <string>
#include <vector>

START_NAMESPACE_DISTRHO

struct DistrhoParameter {
    int hints = 0;
    std::string name;
    std::string short_name;
    std::string symbol;
    std::string unit;
    std::string description;

    float default_value = 0.0f;
    float min_value = 0.0f;
    float max_value = 1.0f;

    std::map<std::string, int> enumeration_values;
    int designation = 0;

    int midi_cc = 0;
    int group_id = -1;
};

struct DistrhoAudioPort {
    int hints = 0;
    std::string name;
    std::string symbol;
    int group_id = -1;
};

struct DistrhoUIInfo {
    int width = DISTRHO_UI_DEFAULT_WIDTH;
    int height = DISTRHO_UI_DEFAULT_HEIGHT;
    bool resizable = true;
    bool debug = false;
    std::string root = "ui";
    std::string entry = "index.html";
};

class DistrhoPluginInfo {
private:
    std::string filename = "distrho_plugin_info.json";

public:
    std::string name = "CsoundDistrho";
    std::string uri = "https://github.com/nonameentername/csound-distrho";
    std::string label = "csound-distrho";
    std::string description = "Csound DISTRHO plugin";
    std::string maker = "csound-distrho";
    std::string homepage = "https://github.com/nonameentername/csound-distrho";
    std::string license = "MIT";
    std::string version = "0.0.1";
    std::string unique_id = "csnd";
    std::string csd = "default.csd";
    DistrhoUIInfo ui;

    std::vector<DistrhoParameter> parameters;
    std::vector<DistrhoAudioPort> input_ports;
    std::vector<DistrhoAudioPort> output_ports;

    std::map<std::string, std::string> state_values;
    std::vector<String> programs;

    DistrhoPluginInfo();
    ~DistrhoPluginInfo();

    uint32_t get_version();
    uint32_t get_unique_id();

    void get_parameter(int p_index, Parameter &p_parameter);
    void get_input_port(int p_index, AudioPort &p_port);
    void get_output_port(int p_index, AudioPort &p_port);

    void load();
};

END_NAMESPACE_DISTRHO

#endif
