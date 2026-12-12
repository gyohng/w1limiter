#include "PluginDSP.h"
#include "PluginGUI.h"
#include "paramsliders.h"
#include "resources.h"

class W1LookAndFeel : public LookAndFeel_V4 {
    void drawToggleButton(Graphics &g, ToggleButton &b, bool shouldDrawButtonAsHighlighted,
                          bool shouldDrawButtonAsDown) override {

        constexpr float s = 20;
        constexpr float b_getHeight = 30.0f;
        auto halfHeight = float(b_getHeight) / 2.0f;

        if (b.getToggleState() ^ shouldDrawButtonAsDown) {
            auto p = res::tickboxSvg->getOutlineAsPath();
            g.setColour(Colour(0xb00088e2));
            g.fillPath(p,
                       p.getTransformToScaleToFit(4.0f + 1.5f, halfHeight - s / 2.0f - 1.5f, s + 1.0f, s + 1.0f, true));

            g.setColour(Colour(0x100088e2));
            g.fillPath(p,
                       p.getTransformToScaleToFit(4.0f + 1.5f, halfHeight - s / 2.0f - 1.5f, s + 1.0f, s + 1.0f,
                                                  true).scaled(1.0, -1.0).translated(0, 57));
        }

        auto font = WComponent::getFont(Component::getApproximateScaleFactorForComponent(&b), res::ifont_ttf, 14);

        g.setColour(b.findColour(ToggleButton::textColourId));
        g.setFont(font);
        auto r = b.getLocalBounds();
        r.removeFromLeft(s + 16);
        g.drawFittedText(b.getButtonText(), r, Justification::centredLeft, 1, 0.7);
    }
} w1lookAndFeel;


class WebLinkButton : public WComponent {
public:
    float alpha = 0;

    void paint(Graphics &g) override {
        g.setColour(Colour(0xffffffff).withAlpha(alpha));
        g.drawEllipse(3, 3, (float) getWidth() - 6, (float) getHeight() - 6, 3.0f);

        g.setColour(Colour(0xff0098f2).withAlpha(alpha * 0.5f));
        g.drawEllipse(4, 4, (float) getWidth() - 8, (float) getHeight() - 8, 2.0f);

        Path p = res::weblinkIcon->getOutlineAsPath();
        g.setColour(Colour(0xff0098f2).withAlpha(alpha * 0.5f));
        g.fillPath(p, p.getTransformToScaleToFit(20, 20, (float) getWidth() - 40, (float) getHeight() - 40, true));
    }

    void tick() override {
        if (isMouseOver()) {
            if (alpha > 0.9998f) {
                if (alpha != 1.0f) {
                    alpha = 1.0f;
                    repaint();
                }
                return;
            }
            alpha += (1.0f - alpha) * 0.2f;
            repaint();
        } else {
            if (alpha < 0.0002f) {
                if (alpha != 0.0f) {
                    alpha = 0.0f;
                    repaint();
                }
                return;
            }
            alpha += (0.0f - alpha) * 0.1f;
            repaint();
        }
    }

    void mouseEnter(const MouseEvent &event) override {
        repaint();
    }

    void mouseExit(const MouseEvent &event) override {
        repaint();
    }

    WebLinkButton() {
        setInterceptsMouseClicks(true, true);
    }
};

PluginGUI::PluginGUI(PluginDSP &p) : AudioProcessorEditorCleanupChildren(p), dsp(p) {
    res::initialiseResources();

    setLookAndFeel(&w1lookAndFeel);

    setOpaque(true);
    setSize(600, 295);
    scaledParent = make_unique<WComponent>();
    scaledParent->setSize(600, 295);
    addAndMakeVisible(scaledParent.get());

    limiterVersionString = String::formatted("George Yohng's   W1 Limiter   %s", res::versionString.toRawUTF8());

    scaledParent->paintBackground = [&](Graphics &g) {
        auto scale = g.getInternalContext().getPhysicalPixelScaleFactor();
        auto compBounds = getLocalBounds();
        auto imageBounds = compBounds * scale;
        if (backgroundCache.isNull() || backgroundCache.getBounds() != imageBounds) {
            backgroundCache = Image(Image::RGB, imageBounds.getWidth(), imageBounds.getHeight(), true);
            Graphics bg(backgroundCache);
            bg.addTransform(AffineTransform::scale(scale));
            paintBackground(bg);
        }

        g.drawImage(backgroundCache, compBounds.toFloat());
    };

    auto thlabel = new WParamEdit(scaledParent.get(), dsp.thresh, Rectangle<int>{320, 96, 62, 18}, "d");
    thlabel->suffix = "dB";
    auto thslider = new Slider2H(scaledParent.get(), Rectangle<int>{194, 115, 204, 42}, dsp.thresh);
    thslider->drawTrack = false;
    auto rslabel = new WParamEdit(scaledParent.get(), dsp.release, Rectangle<int>{320, 157, 62, 18}, "m");
    rslabel->suffix = "ms";
    new Slider2H(scaledParent.get(), Rectangle<int>{194, 176, 204, 42}, dsp.release);

    auto clabel = new WParamEdit(scaledParent.get(), dsp.ceiling, Rectangle<int>{544 + 3, 88, 40, 18}, "d");
    clabel->centreText = true;
    new Slider2V(scaledParent.get(), Rectangle<int>{553, 105, 26, 147}, dsp.ceiling);

    adaptToggle = std::make_unique<ToggleButton>("adapt");
    adaptToggle->setBounds(350, 217, 30, 60);
    scaledParent->addAndMakeVisible(adaptToggle.get());
    adaptToggle->onStateChange = [this]() {
        dsp.adaptRelease->setValueNotifyingHost(adaptToggle->getToggleState() ? 1.0f : 0.0f);
    };
    adaptToggle->setToggleState(dsp.adaptRelease->get(), NotificationType::dontSendNotification);
    dsp.adaptRelease->addListener(this);

    auto wl = new WebLinkButton();
    wl->setBounds(536 + 4 - 2, 0 + 4, 64 - 8, 64 - 8);
    wl->mouseDownHandler = [](const MouseEvent &event) -> bool {
        URL("https://www.yohng.com/software/w1limit.html").launchInDefaultBrowser();
        return true;
    };
    scaledParent->addAndMakeVisible(wl);

    wdisplay = std::make_unique<WComponent>();
    wdisplay->setBounds(390, 84, 150, 170);
    wdisplay->paintBackground = [&](Graphics &g) {
//        g.setColour(Colour(0x7affffff));
//        auto lb = getLocalBounds();
//        g.fillRoundedRectangle(0, 0, (float)getWidth(), (float)getHeight(), 8);
//        g.setColour(Colour(0xe16fc2fd));
//        g.drawRoundedRectangle(0, 0, (float)getWidth(), (float)getHeight(), 8, 1.5f);
        Path p1, p2;
        auto W = wdisplay->getWidth();
        p1.preallocateSpace(2 * W + 16);
        p2.preallocateSpace(2 * W + 16);
        int drawLen = std::min(dsp.displayValidPoints, W);
        int drawStart = dsp.displayPtr - drawLen;
        if (drawStart < 0) drawStart += PluginDSP::NDISPLAYPOINTS;

        int istart = std::max(0, W - drawLen);

        double m = wdisplayMax;
        auto th = pow(10.0, (double)dsp.thresh->get()/20.0);
        if (m < sqrt(0.001)) m = sqrt(0.001);
        if (m < th) m = th;
        m /= 0.66;
        if (m > 1.0) m = 1.0;

        verticalZoom += (m - verticalZoom) * 0.05;

        double vz = 1.0 / verticalZoom;

        double dmax = 0;

        double H = wdisplay->getHeight(), HD2 = H / 2.0;
        float HMAX = float(H - 1);
        p1.startNewSubPath(float(istart), float(HD2));
        p2.startNewSubPath(float(istart), float(HD2));
        for (int i = 0; i < drawLen; i++) {
            int offs = (drawStart + i) % PluginDSP::NDISPLAYPOINTS;
            array<double, 4> dd = dsp.display[offs];
            p1.lineTo(float(i + istart),
                      std::clamp(float(HD2 - std::min(dd[1] * vz, 1.0) * HD2 - 0.5), 0.0f, HMAX));
            p2.lineTo(float(i + istart),
                      std::clamp(float(HD2 - std::min(dd[3] * vz, 1.0) * HD2 - 0.5), 0.0f, HMAX));

            dmax = std::max(dmax, fabs(dd[2]));
            dmax = std::max(dmax, fabs(dd[3]));
        }

        for (int i = drawLen - 1; i >= 0; i--) {
            int offs = (drawStart + i) % PluginDSP::NDISPLAYPOINTS;
            array<double, 4> dd = dsp.display[offs];
            p1.lineTo(float(i + istart),
                      std::clamp(float(HD2 - std::max(dd[0] * vz, -1.0) * HD2 + 0.5), 0.0f, HMAX));
            p2.lineTo(float(i + istart),
                      std::clamp(float(HD2 - std::max(dd[2] * vz, -1.0) * HD2 + 0.5), 0.0f, HMAX));
        }
        p1.closeSubPath();
        p2.closeSubPath();

        wdisplayMax = dmax;

        auto thUp = std::clamp(float(HD2 - th * vz * HD2), 0.0f, HMAX);
        auto thDown = std::clamp(float(HD2 + th * vz * HD2), 0.0f, HMAX);

        g.setColour(Colour(0x660088e2));
        g.fillPath(p1);
        g.setColour(Colour(0xff0088e2));
        g.fillPath(p2);
        g.setColour(Colour(0xbbffffff));
        g.drawLine(0, thUp, W, thUp, 2.0f);
        g.drawLine(0, thDown, W, thDown, 2.0f);
    };

    wdisplay->tickHandler = [&](int frameCounter) {
        if (frameCounter & 1)
            wdisplay->repaint();
    };

    scaledParent->addAndMakeVisible(wdisplay.get());

//    thresh = std::make_unique<HSlider>();
//    addAndMakeVisible(thresh.get());
////    thresh->setRange(-60, 0, 0);
////    thresh->setSliderStyle(juce::Slider::LinearHorizontal);
////    thresh->setTextBoxStyle(juce::Slider::NoTextBox, false, 80, 20);
//    thresh->setBounds(187, 115, 204, 24);
}

PluginGUI::~PluginGUI() {
    if (dsp.adaptRelease)
        dsp.adaptRelease->removeListener(this);

    wdisplay.reset();
    adaptToggle.reset();
    scaledParent.reset();

    if (showCount) {
        showCount = false;
        dsp.openGUIcount--;
    }

    setLookAndFeel(nullptr);
    res::cleanupResources();
}

void PluginGUI::paint(juce::Graphics &g) {
}

void PluginGUI::paintBackground(juce::Graphics &g) {
    g.setImageResamplingQuality(Graphics::ResamplingQuality::highResamplingQuality);
    g.drawImage(res::background, 0, 0, getWidth(), getHeight(),
                0, 0, res::background.getWidth(), res::background.getHeight());

    g.drawImage(res::glowGlobe, 536 + 4 - 2, 0 + 4, 64 - 8, 64 - 8,
                0, 0, res::glowGlobe.getWidth(), res::glowGlobe.getHeight());

    g.setColour(Colour(0xff0098f2));
    Font f(res::ifont_ttf);
    f.setHeight(60.0f);
    f.setExtraKerningFactor(-0.038f);
    g.setFont(f);
    g.drawText("Limiter", 96, 7, 152, 57, juce::Justification::centredLeft, true);

    g.setColour(Colour(0xff0098f2));
    auto w1p = res::w1Svg->getOutlineAsPath();
    w1p.applyTransform(AffineTransform().scaled(0.5, 0.5).translated(19, 17.5));
    g.fillPath(w1p);

    g.setColour(Colour(0x7affffff));
    g.fillRoundedRectangle(21, 98, 147, 141, 8);
    g.setColour(Colour(0xe16fc2fd));
    g.drawRoundedRectangle(21, 98, 147, 141, 8, 1.5f);

    g.drawImage(res::cubeLogo, 40, 126, 107, 113,
                0, 0, res::cubeLogo.getWidth(), res::cubeLogo.getHeight());

    f.setHeight(19.0f);
    f.setExtraKerningFactor(0.0f);
    g.setFont(f);


    Path p;
    juce::GlyphArrangement glyphs;
    f.setHeight(21.0f);
    f.setExtraKerningFactor(-0.005f);
    glyphs.addFittedText(f, "Threshold", 193, 97, 109, 15, juce::Justification::centredLeft, 1);
    glyphs.addFittedText(f, "Release", 193, 160, 109, 15, juce::Justification::centredLeft, 1);
    glyphs.addFittedText(f, "Adaptive Release", 193, 225, 149, 15, juce::Justification::centredLeft, 1);
    f.setHeight(18.0f);
    f.setExtraKerningFactor(0.0f);
    glyphs.addFittedText(f, limiterVersionString, 21, 276, 283, 15, juce::Justification::centredLeft, 1);
    glyphs.addFittedText(f, "Ceiling", 533, 261, 67, 15, juce::Justification::centred, true);

    glyphs.createPath(p);
    DropShadow ds(Colour(0xFFFFFFFF), 3, {0, 0});
    for (int i = 0; i < 4; i++)
        ds.drawForPath(g, p);

//    g.setColour(Colour(0xff0088e2));
//    g.fillPath(p);

    g.setColour(Colour(0xff0088e2));

    f.setHeight(21.0f);
    f.setExtraKerningFactor(-0.005f);
    g.setFont(f);

    g.drawText("Threshold", 193, 97, 109, 15, juce::Justification::centredLeft, true);
    g.drawText("Release", 193, 160, 109, 15, juce::Justification::centredLeft, true);
    g.drawText("Adaptive Release", 193, 225, 149, 15, juce::Justification::centredLeft, true);

    f.setHeight(18.0f);
    f.setExtraKerningFactor(0.0f);
    g.setFont(f);

    g.drawText(limiterVersionString, 21, 276, 283, 15, juce::Justification::centredLeft, true);
    g.drawText("Ceiling", 533, 261, 67, 15, juce::Justification::centred, true);


//    static const int delta[][2] = {
//        {-1, -1},
//        {1,  1},
//        {1,  -1},
//        {-1, 1},
//        {0,  0}
//    };
//    g.setColour(Colour(0x80ffffff));
//    Path p;
//    for (int i = 0; i < 5; i++) {
//        if (i == 4)
//            g.setColour(Colour(0xff0088e2));
//
//        f.setHeight(21.0f);
//        f.setExtraKerningFactor(0.0f);
//        g.setFont(f);
//
//        g.drawText("Threshold", 193 + delta[i][0], 97 + delta[i][1], 109, 15,
//                   juce::Justification::centredLeft, true);
//
//        g.drawText("Release", 193 + delta[i][0], 160 + delta[i][1], 109, 15,
//                   juce::Justification::centredLeft, true);
//
//        g.drawText("Adaptive Release", 193 + delta[i][0], 225 + delta[i][1], 149, 15,
//                   juce::Justification::centredLeft, true);
//
//        f.setHeight(18.0f);
//        f.setExtraKerningFactor(0.0f);
//        g.setFont(f);
//
//        g.drawText(limiterVersionString, 21 + delta[i][0], 276 + delta[i][1], 283, 15,
//                   juce::Justification::centredLeft, true);
//
//        g.drawText("Ceiling", 533 + delta[i][0], 261 + delta[i][1], 67, 15,
//                   juce::Justification::centred, true);
//
//    }
}

void PluginGUI::resized() {
    // This is generally where you'll want to lay out the positions of any
    // subcomponents in your editor..
}

static void traverseTick(int frameCounter, Component *comp) { // NOLINT(misc-no-recursion)
    if (!comp) return;
    if (!comp->isVisible()) return;

    WComponent *wcomp;
    if ((wcomp = dynamic_cast<WComponent *>(comp)) != nullptr) {
        wcomp->tick(frameCounter);
    }

    for (auto child: comp->getChildren()) {
        traverseTick(frameCounter, child);
    }
}

void PluginGUI::timerCallback() {
    if (!isShowing()) return;
    traverseTick(frameCounter, this);
    frameCounter++;
    if (frameCounter < 0) {
        frameCounter = 0;
    }
}

void PluginGUI::visibilityChanged() {
    Component::visibilityChanged();

    if (isVisible()) {
        startTimerHz(60);
        if (!showCount) {
            showCount = true;
            dsp.openGUIcount++;
        }
    } else {
        stopTimer();
        if (showCount) {
            showCount = false;
            dsp.openGUIcount--;
        }
    }
}

void PluginGUI::parameterValueChanged(int parameterIndex, float newValue) {
    if (parameterIndex == dsp.adaptRelease->getParameterIndex()) {
        adaptToggle->setToggleState(newValue > 0.5f, NotificationType::dontSendNotification);
    }
}

void PluginGUI::parameterGestureChanged(int parameterIndex, bool gestureIsStarting) {

}

