#include "csound_distrho_ui.h"
#include "csound_distrho_gui_widget.h"

START_NAMESPACE_DISTRHO

CsoundDistrhoUI::CsoundDistrhoUI() : UI(DISTRHO_UI_DEFAULT_WIDTH, DISTRHO_UI_DEFAULT_HEIGHT) {
}

CsoundDistrhoUI::~CsoundDistrhoUI() {
}

void CsoundDistrhoUI::programLoaded(uint32_t index) {
    (void)index;
}

void CsoundDistrhoUI::parameterChanged(const uint32_t index, const float value) {
    (void)index;
    (void)value;
}

void CsoundDistrhoUI::uiIdle() {
}

void CsoundDistrhoUI::stateChanged(const char *key, const char *value) {
    (void)key;
    (void)value;
}

UI *createUI() {
    return new CsoundDistrhoUI();
}

END_NAMESPACE_DISTRHO
