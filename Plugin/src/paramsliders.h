#pragma once

#include "wcomponent.h"

class WParamEdit : public WComponent, public AudioProcessorParameter::Listener, public TextEditor::Listener {
public:
    AudioParameterFloat &param;
    float oldValue = -10000000;
    String flags;
    String suffix;
    int rightBorder = 0;
    bool centreText = false;
    std::unique_ptr<TextEditor> editor;
    std::function<void()> onChange = nullptr;

    WParamEdit(WComponent *parent, AudioParameterFloat *param, Rectangle<int> bounds, const char *flags = "",
               std::function<void()> onChange = nullptr);

    ~WParamEdit() override;

    void paint(Graphics &g) override;
    [[nodiscard]] String getText() const;
    Font getFont();
    void parameterValueChanged(int parameterIndex, float newValue) override;
    void parameterGestureChanged(int parameterIndex, bool gestureIsStarting) override;
    void inputAttemptWhenModal() override;
    void mouseDown(const MouseEvent &event) override;
    void textEditorTextChanged(TextEditor &) override;
    void textEditorReturnKeyPressed(TextEditor &te) override;
    void textEditorEscapeKeyPressed(TextEditor &) override;
    void textEditorFocusLost(TextEditor &) override;
};

class Slider1H : public WComponent, public AudioProcessorParameter::Listener {
public:
    AudioParameterFloat &param;
    std::function<void()> onChangeComplete = nullptr;
    std::function<double()> getParamValue = nullptr;
    std::function<double()> getParamDefaultValue = nullptr;
    std::function<void(double)> setParamValue = nullptr;
    double Xalpha = 0.0;
    std::tuple<double, double, double> pressPoint = {0, 0, -1};
    float lastPaintedValue = -100000.0;
    int handleLength = 46;
    int handleShift = 3;
    int handleImageWidth = 46;
    int handleImageHeight = 21;
    bool drawTrack = false;
    Image handleImageBright;

    explicit Slider1H(WComponent *parent, Rectangle<int> bounds, AudioParameterFloat *param,
                      std::function<void()> onChange = nullptr);

    ~Slider1H() override;

    void paint(Graphics &g) override;
    void tick(int frameCounter) override;
    void mouseDoubleClick(const MouseEvent &e) override;
    void mouseDown(const MouseEvent &e) override;
    void mouseUp(const MouseEvent &e) override;
    void mouseDrag(const MouseEvent &e) override;
    void mouseEnter(const MouseEvent &e) override;
    void mouseExit(const MouseEvent &e) override;

    [[nodiscard]] virtual Image &getHandleImage() const;
    [[nodiscard]] virtual Image &getBrightHandleImage();
    void parameterValueChanged(int parameterIndex, float newValue) override;
    void parameterGestureChanged(int parameterIndex, bool gestureIsStarting) override;
    void mouseWheelMove(const MouseEvent &event, const MouseWheelDetails &wheel) override;
};

class Slider2H : public Slider1H {
public:
    Slider2H(WComponent *parent, Rectangle<int> bounds, AudioParameterFloat *param,
             std::function<void()> onChangeComplete = nullptr);

    [[nodiscard]] Image &getHandleImage() const override;
};


class Slider1V : public Slider1H {
public:
    Slider1V(WComponent *parent, Rectangle<int> bounds, AudioParameterFloat *param,
             std::function<void()> onChangeComplete = nullptr);

    [[nodiscard]] Image &getHandleImage() const override;

    void paint(Graphics &g) override;
    void mouseDrag(const MouseEvent &e) override;
};

class Slider2V : public Slider1V {
public:
    Slider2V(WComponent *parent, Rectangle<int> bounds, AudioParameterFloat *param,
             std::function<void()> onChangeComplete = nullptr);

    [[nodiscard]] Image &getHandleImage() const override;
};
