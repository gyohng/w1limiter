#pragma once

#include "JuceHeader.h"
#include "memory"

namespace res {

extern Image background, cubeLogo, imgSlider1H, imgSlider2H, imgSlider1V, imgSlider2V, glowGlobe;
extern std::unique_ptr<Drawable> tickboxSvg, w1Svg, weblinkIcon;
extern String versionString;
extern Typeface::Ptr ifont_ttf, opensans_ttf;

extern void initialiseResources();
extern void cleanupResources();

} // namespace res
