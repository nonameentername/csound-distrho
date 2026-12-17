#ifndef CSOUND_DISTRHO_PLUGIN_H
#define CSOUND_DISTRHO_PLUGIN_H

#include "DistrhoPlugin.hpp"

#include <csound.hpp>

#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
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
    std::string csd;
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
    std::unique_ptr<Csound> csound;
    std::mutex csound_mutex;

    bool csound_ready = false;
    double current_sample_rate = 44100.0;
    int ksmps = 32;
    int ksmps_pos = 0;
    int csound_in_channels = 0;
    int csound_out_channels = 0;
    double csound_0dbfs = 1.0;

    std::vector<uint8_t> midi_in_queue;
    size_t midi_in_read_pos = 0;
    std::vector<MidiEvent> midi_out_queue;

    static constexpr uint32_t MIDI_NOTE_MASK_PARAM_COUNT = 6;
    static constexpr uint32_t MIDI_NOTE_MASK_BITS_PER_PARAM = 22;
    std::atomic<uint64_t> active_notes_lo{0};
    std::atomic<uint64_t> active_notes_hi{0};

    void init_csound(double sample_rate);
    void cleanup_csound();
    void push_midi_in(const MidiEvent &event);
    void track_midi_note_event(const MidiEvent &event);

    static int32_t open_midi_in_callback(CSOUND *csound, void **userData, const char *devName);
    static int32_t read_midi_data_callback(CSOUND *csound, void *userData, unsigned char *mbuf, int nbytes);
    static int32_t close_midi_in_callback(CSOUND *csound, void *userData);
    static int32_t open_midi_out_callback(CSOUND *csound, void **userData, const char *devName);
    static int32_t write_midi_data_callback(CSOUND *csound, void *userData, const unsigned char *mbuf, int nbytes);
    static int32_t close_midi_out_callback(CSOUND *csound, void *userData);
    static FILE *open_file_callback(CSOUND *csound, const char *filename, const char *mode);
    static void *open_sound_file_callback(CSOUND *csound, const char *filename, int32_t mode, void *userdata);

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

    void deactivate() override;

    void sampleRateChanged(double newSampleRate) override;

    void run(const float **inputs, float **outputs, uint32_t numSamples, const MidiEvent *midiEvents,
             uint32_t midiEventCount) override;

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CsoundDistrhoPlugin)
};

END_NAMESPACE_DISTRHO

#endif
