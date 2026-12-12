#include "paramsliders.h"

#include <utility>
#include "PluginDSP.h"
#include "resources.h"
#include "imageutils.h"

using namespace std;
using namespace res;

WParamEdit::WParamEdit(WComponent *parent, AudioParameterFloat *param, Rectangle<int> bounds, const char *flags,
                       std::function<void()> onChange)
    : param(*param), flags(flags), onChange(std::move(onChange)) {
    setInterceptsMouseClicks(true, true);
    setBounds(bounds);
    parent->addAndMakeVisible(this);
    param->addListener(this);
}

WParamEdit::~WParamEdit() {
    param.removeListener(this);
}

String WParamEdit::getText() const {
    String text;
    if (flags.containsChar('v')) {
        double v = param.convertTo0to1(param.get());
        v = v * v;
        if (v < 0.00001)
            return "-inf";
        v = 20.0 * log10(v);
        v = round(v * 10.0) / 10.0;
        text = {v, 1};
        if (text == "-0.0") text = "0.0";
        return text;
    }

    if (flags.containsChar('d')) {
        auto v = (double) param.get();
        v = round(v * 10.0) / 10.0;
        text = {v, 1};
        if (text == "-0.0") text = "0.0";
        return text;
    }

    if (flags.containsChar('m')) {
        double v = param.get();
        v *= 1000;
        if (v < 10) text = {v, 1};
        else text = {round(v), 0};
        if (text == "-0.0") text = "0.0";
        return text;
    }

    if (flags.containsChar('i')) {
        text = {round(param.get()), 0};
        if (text == "-0") text = "0";
        return text;
    }

    return param.getCurrentValueAsText();
}

Font WParamEdit::getFont() {
    return WComponent::getFont(opensans_ttf, 16).withExtraKerningFactor(-0.015f);
}

void WParamEdit::paint(Graphics &g) {
    g.setFont(getFont());
    g.setColour(Colour(0xff0098f2));

    if (editor && editor->isShowing())
        return;

    auto localBounds = getLocalBounds();
    localBounds.removeFromRight(2);

    auto s = getText() + suffix;
    auto just = centreText ? Justification::centred : Justification::centredRight;

    g.setColour(Colour(0xa0ffffff));
    localBounds.translate(0, 1);
    g.drawFittedText(s, localBounds, just, 1, 0.7);
    localBounds.translate(0, -2);
    g.drawFittedText(s, localBounds, just, 1, 0.7);
    localBounds.translate(-1, 1);
    g.drawFittedText(s, localBounds, just, 1, 0.7);
    localBounds.translate(2, 0);
    g.drawFittedText(s, localBounds, just, 1, 0.7);
    localBounds.translate(-1, 0);
    g.setColour(Colour(0xff0098f2));
    g.drawFittedText(s, localBounds, just, 1, 0.7);

}

void WParamEdit::parameterValueChanged(int parameterIndex, float newValue) {
    if (oldValue != newValue) {
        oldValue = newValue;
        repaint();
    }
}

void WParamEdit::parameterGestureChanged(int parameterIndex, bool gestureIsStarting) {

}

void WParamEdit::inputAttemptWhenModal() {
    if (isCurrentlyModal())
        exitModalState(0);

    if (editor)
        textEditorReturnKeyPressed(*editor);
}

void WParamEdit::mouseDown(const MouseEvent &event) {
    if (getLocalBounds().contains(event.getPosition())) {
        editor = make_unique<TextEditor>();
        repaint();
        auto just = centreText ? Justification::centred : Justification::centredRight;
        editor->setBorder(BorderSize<int>(0));
        editor->setText(getText() + suffix, false);
        editor->setBounds(0, 0, getWidth() - rightBorder, getHeight() - 1);
        editor->setFont(getFont());
        editor->setJustification(just);
        editor->applyFontToAllText(getFont());
        editor->applyColourToAllText(Colour(0xff0098f2));
        editor->setColour(TextEditor::textColourId, Colour(0xff0098f2));
        editor->setColour(TextEditor::highlightColourId, Colour(0x800098f2));
        editor->setColour(TextEditor::highlightedTextColourId, Colour(0xffffffff));
        editor->setColour(TextEditor::backgroundColourId, Colour(0x00000000));
        editor->setColour(TextEditor::outlineColourId, Colour(0x00FFFFFF));
        editor->setColour(TextEditor::focusedOutlineColourId, Colour(0x00FFFFFF));
        editor->setCaretPosition(0);
        editor->moveCaretToEnd(true);
        editor->setMouseClickGrabsKeyboardFocus(true);

        addAndMakeVisible(editor.get());

        editor->addListener(this);
        enterModalState(false);
        editor->grabKeyboardFocus();
    } else {
        if (isCurrentlyModal())
            exitModalState(0);
        if (editor)
            textEditorReturnKeyPressed(*editor);
        WComponent::mouseDown(event);
    }
}

void WParamEdit::textEditorTextChanged(TextEditor &) {

}

void WParamEdit::textEditorReturnKeyPressed(TextEditor &te) {
    textEditorFocusLost(te);
}

void WParamEdit::textEditorEscapeKeyPressed(TextEditor &) {
    editor.reset();
    exitModalState(0);
}

void WParamEdit::textEditorFocusLost(TextEditor &) {
    String val = editor->getText();
    editor.reset();
    exitModalState(0);
    val = val.trim();
    if (val.endsWith(suffix))
        val = val.substring(0, val.length() - suffix.length());
    val = val.trim();

    if ((flags.containsChar('v') || flags.containsChar('d')) &&
        (val.toLowerCase() == "inf" || val.toLowerCase() == "-inf"))
        val = "-1000";

    CharPointer_UTF8 cval(val.getCharPointer());
    double v = CharacterFunctions::readDoubleValue(cval);

    if (cval.isEmpty()) {
        param.beginChangeGesture();
        if (flags.containsChar('m'))
            v /= 1000;

        if (flags.containsChar('v')) {
            if (v < -88.0) {
                param.setValueNotifyingHost(0.0f);
            } else {
                v = pow(10.0, chop(v) / 20.0);
                param.setValueNotifyingHost(float(sqrt(v))); // 0...1
            }
        } else
            param = float(chop(v));
        param.endChangeGesture();
        if (onChange) onChange();
    }

    repaint();
}

Slider1H::Slider1H(WComponent *parent, Rectangle<int> bounds, AudioParameterFloat *param,
                   std::function<void()> onChange)
    : WComponent(), param(*param), onChangeComplete(std::move(onChange)) {
    setInterceptsMouseClicks(true, true);
    setBounds(bounds);
    setPaintingIsUnclipped(true);
    parent->addAndMakeVisible(this);
    param->addListener(this);

    getParamValue = [this]() {
        const auto &p = dynamic_cast<AudioProcessorParameterWithID &>(this->param);
        return p.getValue();
    };

    getParamDefaultValue = [this]() {
        const auto &p = dynamic_cast<AudioProcessorParameterWithID &>(this->param);
        return p.getDefaultValue();
    };

    setParamValue = [this](double v) {
        this->param.setValueNotifyingHost(float(v));
    };
}

Slider1H::~Slider1H() {
    param.removeListener(this);
}

void Slider1H::tick(int frameCounter) {
    if (!isShowing()) return;

    if (frameCounter & 1) {
        auto x1 = get<2>(pressPoint) != -1;
        auto x2 = false; // hover, disabled for now

        auto newAlpha = (x1 || x2) ? 1.0 : 0.0;

        if (fabs(Xalpha - newAlpha) < 0.001) {
            if (Xalpha != newAlpha) {
                Xalpha = newAlpha;
                repaint();
            }
        } else {
            if (newAlpha > Xalpha) {
                Xalpha = Xalpha + (-Xalpha + newAlpha) * 0.7;
            } else {
                Xalpha = Xalpha + (-Xalpha + newAlpha) * 0.2;
            }
            repaint();
        }
    }
}

void Slider1H::mouseDoubleClick(const MouseEvent &e) {
    setParamValue(getParamDefaultValue());
    if (onChangeComplete) onChangeComplete();
    pressPoint = {0, 0, -1};
}

void Slider1H::mouseDown(const MouseEvent &e) {
    if (e.mods.isRightButtonDown() || e.mods.isCtrlDown() || e.getNumberOfClicks() > 1) {
        setParamValue(getParamDefaultValue());
        if (onChangeComplete) onChangeComplete();
        pressPoint = {0, 0, -1};
        return;
    }

    // check if left mouse button is down
    if (!e.mods.isLeftButtonDown()) return;
    pressPoint = {e.x, e.y, getParamValue()};
    repaint();
}

void Slider1H::mouseUp(const MouseEvent &e) {
    if (get<2>(pressPoint) == -1) return;
    pressPoint = {0, 0, -1};
    if (onChangeComplete) onChangeComplete();
    repaint();
}

void Slider1H::mouseDrag(const MouseEvent &e) {
    if (!e.mods.isLeftButtonDown()) return;
    if (get<2>(pressPoint) == -1) return;

    double factor = 1.0;
    if (e.mods.isShiftDown()) factor = 0.25; // slow movement

    auto value2 = get<2>(pressPoint) - factor * (get<0>(pressPoint) - e.x) / (0.0 + getWidth() - handleLength);
    if (value2 < 0.0) value2 = 0.0;
    if (value2 > 1.0) value2 = 1.0;

    auto vf = float(value2);
    bool bdiff = false;

    if (float (getParamValue()) != vf) {
        setParamValue(vf);
        bdiff = true;
    }

    value2 = getParamValue();

    if (bdiff) {
        auto x = (value2 - get<2>(pressPoint)) * (0.0 + getWidth() - handleLength) / factor + get<0>(pressPoint);
        pressPoint = {x, get<1>(pressPoint), value2};
    }

    if (fabs(lastPaintedValue - value2) > 0.00001) {
        repaint();
    }
}

void Slider1H::mouseEnter(const MouseEvent &e) {
    repaint();
}

void Slider1H::mouseExit(const MouseEvent &e) {
    repaint();
}

Image &Slider1H::getHandleImage() const { return imgSlider1H; }

void Slider1H::paint(Graphics &g) {
    auto cvalue = getParamValue();
    auto v = double(getWidth() - handleLength) * cvalue;
    setImageResamplingCrisp(g);

//    if (drawTrack) {
//        static array<Colour, 7> colours = {
//            Colour(0xFFFFFFFF),
//            Colour(0xFFdbecfe),
//            Colour(0xFF96caf6),
//            Colour(0xFF5abef7),
//            Colour(0xFF6bc4f9),
//            Colour(0xFF81cef1),
//            Colour(0xFF91c8e8)};
//
//        auto height = getHeight();
//        for (int i = 0; i < (int) colours.size(); i++) {
//            g.setColour(colours[i]);
//            g.fillRect(float(i + 7), float(height - 3 - v), 1.0f, float(v));
//        }
////
////        if (Xalpha>0.001)
////        {
////            p.push();
////            p.operator=Painter.ADD;
////
////            for(var i=0;i<colors.len();i++)
////            {
////                p.setColor(colors[i],Xalphaint);
////                p.rect(i+7,height-3-v,1,v);
////                p.fill();
////            }
////            p.pop();
////        }
//    }
    if (drawTrack) {
        static array<Colour, 8> colours = {
            Colour(0xFFFFFFFF),
            Colour(0xFFDBF3FF),
            Colour(0xFF96D6FF),
            Colour(0xFF52C4FF),
            Colour(0xFF3EC3FF),
            Colour(0xFF4FCAFF),
            Colour(0xFF5ED4FF),
            Colour(0xFF74CAFB),
        };

        auto height = getHeight();
        for (int i = 0; i < (int) colours.size(); i++) {
            Colour a = colours[i];
            Colour b = a.withMultipliedSaturationHSL(1.2).brighter(0.2);
            a = a.interpolatedWith(b, float(Xalpha));
            g.setColour(a);
            g.fillRect(0.0f, float(i + 8), float(v), 1.0f);
        }
    }

    g.setColour(Colour(0xFFFFFFFF));
    g.drawImageWithin(getHandleImage(), int(round(v - handleShift)), 0, handleImageWidth, handleImageHeight,
                      RectanglePlacement::stretchToFit);

    if (Xalpha > 0.001) {
        g.setOpacity(float(Xalpha));
        g.drawImageWithin(getBrightHandleImage(), int(round(v - handleShift)), 0, handleImageWidth, handleImageHeight,
                          RectanglePlacement::stretchToFit);
    }

    lastPaintedValue = float(cvalue);
}

void Slider1H::parameterValueChanged(int parameterIndex, float newValue) {
    auto cvalue = getParamValue();
    if (float(cvalue) != float(lastPaintedValue)) {
        repaint();
    }
}

void Slider1H::parameterGestureChanged(int parameterIndex, bool gestureIsStarting) {
    repaint();
}

Image &Slider1H::getBrightHandleImage() {
    if (handleImageBright.isNull())
        handleImageBright = amplifyImage<true>(getHandleImage(), 1.28);
    return handleImageBright;

}

void Slider1H::mouseWheelMove(const MouseEvent &event, const MouseWheelDetails &wheel) {
    auto delta = wheel.deltaX - wheel.deltaY;
    if (event.mods.isShiftDown()) delta *= 0.25; // slow movement
    setParamValue(std::clamp(getParamValue() + delta * 0.25f, 0.0, 1.0));
}

Slider2H::Slider2H(WComponent *parent, Rectangle<int> bounds, AudioParameterFloat *param,
                   std::function<void()> onChangeComplete)
    : Slider1H(parent, bounds, param, std::move(onChangeComplete)) {
    handleLength = 28;
    handleShift = 5;
    handleImageWidth = 19;
    handleImageHeight = 42;
    drawTrack = true;
}

Image &Slider2H::getHandleImage() const {
    return imgSlider2H;
}

Slider1V::Slider1V(WComponent *parent, Rectangle<int> bounds, AudioParameterFloat *param,
                   std::function<void()> onChangeComplete)
    : Slider1H(parent, bounds, param, std::move(onChangeComplete)) {
    handleLength = 47;
    handleShift = 22;
    handleImageWidth = 20;
    handleImageHeight = 47;
}

Image &Slider1V::getHandleImage() const {
    return imgSlider1V;
}

void Slider1V::mouseDrag(const MouseEvent &e) {
    if (!e.mods.isLeftButtonDown()) return;
    if (get<2>(pressPoint) == -1) return;

    double factor = 1.0;
    if (e.mods.isShiftDown()) factor = 0.25; // slow movement

    auto value2 = get<2>(pressPoint) + factor * (get<1>(pressPoint) - e.y) / (0.0 + getHeight() - handleLength);
    if (value2 < 0.0) value2 = 0.0;
    if (value2 > 1.0) value2 = 1.0;

    auto vf = float(value2);
    bool bdiff = false;

    if (float (getParamValue()) != vf) {
        setParamValue(vf);
        bdiff = true;
    }

    value2 = getParamValue();

    if (bdiff) {
        auto y = -(value2 - get<2>(pressPoint)) * (0.0 + getHeight() - handleLength) / factor + get<1>(pressPoint);
        pressPoint = {get<0>(pressPoint), y, value2};
    }

    if (fabs(lastPaintedValue - value2) > 0.00001) {
        repaint();
    }
}

void Slider1V::paint(Graphics &g) {
    auto cvalue = getParamValue();
    auto v = double(getHeight() - handleLength) * cvalue;
    double height2 = getHeight() - handleLength * 0.5 - handleShift;

    setImageResamplingCrisp(g);

    if (drawTrack) {
        static array<Colour, 8> colours = {
            Colour(0xFFFFFFFF),
            Colour(0xFFDBF3FF),
            Colour(0xFF96D6FF),
            Colour(0xFF52C4FF),
            Colour(0xFF3EC3FF),
            Colour(0xFF4FCAFF),
            Colour(0xFF5ED4FF),
            Colour(0xFF74CAFB),
        };

        auto height = getHeight();
        for (int i = 0; i < (int) colours.size(); i++) {
            Colour a = colours[i];
            Colour b = a.withMultipliedSaturationHSL(1.2).brighter(0.2);
            a = a.interpolatedWith(b, float(Xalpha));
            g.setColour(a);
            g.fillRect(float(i + 9), float(height - 3 - v), 1.0f, float(v));
        }
    }

    g.setColour(Colour(0xFFFFFFFF));
    g.drawImageWithin(getHandleImage(), 0, int(round(height2 - v)), handleImageWidth, handleImageHeight,
                      RectanglePlacement::stretchToFit);

    if (Xalpha > 0.001) {
        g.setOpacity(float(Xalpha));
        g.drawImageWithin(getBrightHandleImage(), 0, int(round(height2 - v)), handleImageWidth, handleImageHeight,
                          RectanglePlacement::stretchToFit);
    }

    lastPaintedValue = float(cvalue);
}

Slider2V::Slider2V(WComponent *parent, Rectangle<int> bounds, AudioParameterFloat *param,
                   std::function<void()> onChangeComplete)
    : Slider1V(parent, bounds, param, std::move(onChangeComplete)) {

    handleLength = 21;
    handleShift = 10;
    handleImageWidth = 26;
    handleImageHeight = 25;
    drawTrack = true;
}

Image &Slider2V::getHandleImage() const {
    return imgSlider2V;
}
