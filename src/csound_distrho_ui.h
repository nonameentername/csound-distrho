#ifndef CSOUND_DISTRHO_UI_H
#define CSOUND_DISTRHO_UI_H

#include "DistrhoPlugin.hpp"
#include "DistrhoPluginUtils.hpp"
#include "DistrhoStandaloneUtils.hpp"
#include "DistrhoUI.hpp"

START_NAMESPACE_DISTRHO

class CsoundDistrhoUI : public UI {
public:
    CsoundDistrhoUI();
    ~CsoundDistrhoUI();

protected:
    void programLoaded(uint32_t index) override;

    void parameterChanged(const uint32_t index, const float value) override;

    void uiIdle() override;

    void stateChanged(const char *key, const char *value) override;

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CsoundDistrhoUI)
};

END_NAMESPACE_DISTRHO

#endif
