#include "wcomponent.h"
#include "PluginGUI.h"


WComponent::WComponent() {
    paintBackground = [](Graphics &g) {
        //g.fillAll(Colours::black);
    };
}

void WComponent::paint(Graphics &g) {
    paintBackground(g);
}

void WComponent::tick(int frameCounter) {
    if (tickHandler) tickHandler(frameCounter);
    tick();
}

void WComponent::tick() {
}

void WComponent::mouseDown(const MouseEvent &event) {
    if (mouseDownHandler) {
        if (!mouseDownHandler(event))
            Component::mouseDown(event);
    } else
        Component::mouseDown(event);

}

void WComponent::mouseUp(const MouseEvent &event) {
    if (mouseUpHandler) {
        if (!mouseUpHandler(event))
            Component::mouseUp(event);
    } else
        Component::mouseUp(event);
}

WComponent::~WComponent() {
    deleteAllChildren();
    if (cleanup) {
        cleanup();
    }
}

Font WComponent::getFont(Typeface *typeface, double size) {
    double sc = getApproximateScaleFactorForComponent(this);
    double scale = round(size * sc) / sc;
    if (fabs(scale-round(scale)) < 0.01) scale = round(scale);
    return Font(typeface).withHeight((float)scale);
}

Font WComponent::getFont(double sc, Typeface *typeface, double size) {
    double scale = round(size * sc) / sc;
    if (fabs(scale-round(scale)) < 0.01) scale = round(scale);
    return Font(typeface).withHeight((float)scale);
}

void WComponent::setImageResamplingCrisp(Graphics &g) {
    // get true pixel scale of the graphics context
    double sc = g.getInternalContext().getPhysicalPixelScaleFactor();

    if (fabs(sc - 1.0) < 0.05) {
        g.setImageResamplingQuality(Graphics::lowResamplingQuality);
        return;
    }

    g.setImageResamplingQuality(Graphics::highResamplingQuality);
}
