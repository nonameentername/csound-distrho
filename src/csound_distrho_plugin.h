#ifndef CSOUND_DISTRHO_PLUGIN_H
#define CSOUND_DISTRHO_PLUGIN_H

#include "DistrhoPlugin.hpp"

#include <map>
#include <memory>
#include <string>
#include <vector>

START_NAMESPACE_DISTRHO

class CsoundDistrhoPluginState {
public:
    std::string name;
    std::string label;
    std::string description;
    std::string maker;
    std::string home_page;
    std::string license;
    uint32_t version = d_version(0, 0, 1);
    int64_t unique_id = d_cconst('c', 's', 'n', 'd');
    std::vector<std::unique_ptr<Parameter>> parameters;
    std::vector<float> parameter_values;
    std::vector<std::unique_ptr<AudioPort>> input_ports;
    std::vector<std::unique_ptr<AudioPort>> output_ports;
    std::vector<std::unique_ptr<State>> state_values;
    std::map<std::string, int> state_lookup;
    std::vector<std::string> current_state_values;
    std::vector<String> programs;
};

class CsoundDistrhoPlugin : public Plugin {
private:
    CsoundDistrhoPluginState *state;

public:
    CsoundDistrhoPlugin(CsoundDistrhoPluginState *p_state, uint32_t parameterCount, uint32_t programCount,
                        uint32_t stateCount);
    ~CsoundDistrhoPlugin();

protected:
    const char *getName() const override;

    const char *getLabel() const override;

    const char *getDescription() const override;

    const char *getMaker() const override;

    const char *getHomePage() const override;

    const char *getLicense() const override;

    uint32_t getVersion() const override;

    int64_t getUniqueId() const override;

    void initProgramName(uint32_t index, String &programName) override;

    void loadProgram(uint32_t index) override;

    void initAudioPort(const bool input, const uint32_t index, AudioPort &port) override;

    void initParameter(const uint32_t index, Parameter &parameter) override;

    float getParameterValue(const uint32_t index) const override;

    void setParameterValue(const uint32_t index, const float value) override;

    String getState(const char *key) const override;

    void setState(const char *key, const char *value) override;

    void initState(uint32_t p_index, State &p_state) override;

    void activate() override;

    void run(const float **inputs, float **outputs, uint32_t numSamples, const MidiEvent *midiEvents,
             uint32_t midiEventCount) override;

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CsoundDistrhoPlugin)
};

END_NAMESPACE_DISTRHO

#endif
