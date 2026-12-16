#ifndef CSOUND_DISTRHO_GUI_WIDGET_H
#define CSOUND_DISTRHO_GUI_WIDGET_H

#include "TopLevelWidget.hpp"
#include "Widget.hpp"

START_NAMESPACE_DGL

class CsoundDistrhoGuiWidget : public TopLevelWidget {
protected:
    void onDisplay() override;

    bool onKeyboard(const Widget::KeyboardEvent &) override;
    bool onCharacterInput(const Widget::CharacterInputEvent &) override;
    bool onMouse(const Widget::MouseEvent &) override;
    bool onMotion(const Widget::MotionEvent &) override;
    bool onScroll(const Widget::ScrollEvent &) override;

public:
    CsoundDistrhoGuiWidget(Window &p_window);
    ~CsoundDistrhoGuiWidget() override;
};

END_NAMESPACE_DGL

#endif
