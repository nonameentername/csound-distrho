#include "csound_distrho_gui_widget.h"
#include "DistrhoUI.hpp"
#include "TopLevelWidget.hpp"
#include "Widget.hpp"
#include "Window.hpp"

START_NAMESPACE_DGL

CsoundDistrhoGuiWidget::CsoundDistrhoGuiWidget(Window &p_window) : TopLevelWidget(p_window) {
}

CsoundDistrhoGuiWidget::~CsoundDistrhoGuiWidget() {
}

void CsoundDistrhoGuiWidget::onDisplay() {
}

bool CsoundDistrhoGuiWidget::onKeyboard(const Widget::KeyboardEvent &) {
    return false;
}

bool CsoundDistrhoGuiWidget::onCharacterInput(const Widget::CharacterInputEvent &) {
    return false;
}

bool CsoundDistrhoGuiWidget::onMouse(const Widget::MouseEvent &) {
    return false;
}

bool CsoundDistrhoGuiWidget::onMotion(const Widget::MotionEvent &) {
    return false;
}

bool CsoundDistrhoGuiWidget::onScroll(const Widget::ScrollEvent &) {
    return false;
}

END_NAMESPACE_DGL
