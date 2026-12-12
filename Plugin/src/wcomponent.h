#pragma once

#include "JuceHeader.h"

class WComponent : public Component {
public:
    WComponent();
    ~WComponent() override;

    void paint(Graphics &g) override;
    void mouseDown(const MouseEvent &event) override;
    void mouseUp(const MouseEvent &event) override;

    virtual void tick(int frameCounter);
    virtual void tick();

    //void fadeout(double factor = 0.7);

    Font getFont(Typeface *typeface, double size);
    static Font getFont(double sc, Typeface *typeface, double size);

    void setImageResamplingCrisp(Graphics &g);

public:
    std::function<void(Graphics &)> paintBackground;
    std::function<bool(const MouseEvent &event)> mouseDownHandler;
    std::function<bool(const MouseEvent &event)> mouseUpHandler;
    std::function<void(int)> tickHandler;
    std::function<void()> cleanup;
};

