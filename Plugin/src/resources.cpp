#include "resources.h"

extern const char *g_JucePlugin_VersionString;

namespace res {

Image background, cubeLogo, imgSlider1H, imgSlider2H, imgSlider1V, imgSlider2V, glowGlobe;
std::unique_ptr<Drawable> tickboxSvg, w1Svg, weblinkIcon;
String versionString;
Typeface::Ptr ifont_ttf, opensans_ttf;
static CriticalSection imageCreationLock;

std::atomic_int resourceRefCount(0);

void initialiseResources() {
    ScopedLock sl(imageCreationLock);
    ++resourceRefCount;
    if (resourceRefCount > 1) return;
    if (!background.isNull()) return;

    // version
    versionString = String(g_JucePlugin_VersionString);

    // register images

    background = ImageFileFormat::loadFrom(BinaryData::background_jpg, BinaryData::background_jpgSize);
    cubeLogo = ImageFileFormat::loadFrom(BinaryData::logoisolatedsmall_png, BinaryData::logoisolatedsmall_pngSize);
    imgSlider1H = ImageFileFormat::loadFrom(BinaryData::handleh_png, BinaryData::handleh_pngSize);
    imgSlider2H = ImageFileFormat::loadFrom(BinaryData::handleh_png, BinaryData::handleh_pngSize);
    imgSlider1V = ImageFileFormat::loadFrom(BinaryData::handlev_png, BinaryData::handlev_pngSize);
    imgSlider2V = ImageFileFormat::loadFrom(BinaryData::handlev_png, BinaryData::handlev_pngSize);
    glowGlobe = ImageFileFormat::loadFrom(BinaryData::glowglobe_png, BinaryData::glowglobe_pngSize);

    tickboxSvg = Drawable::createFromImageData(BinaryData::tickbox_svg, BinaryData::tickbox_svgSize);
    w1Svg = Drawable::createFromImageData(BinaryData::w1_svg, BinaryData::w1_svgSize);
    weblinkIcon = Drawable::createFromImageData(BinaryData::uprightfromsquaresolid_svg,
                                                BinaryData::uprightfromsquaresolid_svgSize);

    // register fonts
    ifont_ttf = Typeface::createSystemTypefaceFor(BinaryData::ifont_ttf, BinaryData::ifont_ttfSize);
    opensans_ttf = Typeface::createSystemTypefaceFor(BinaryData::opensans_ttf, BinaryData::opensans_ttfSize);
}

void cleanupResources() {
    ScopedLock sl(imageCreationLock);
    --resourceRefCount;
    if (resourceRefCount != 0) {
        jassert(resourceRefCount > 0);
        return;
    }

    background = Image();
    cubeLogo = Image();
    imgSlider1H = Image();
    imgSlider2H = Image();
    imgSlider1V = Image();
    imgSlider2V = Image();
    glowGlobe = Image();

    tickboxSvg.reset();
    w1Svg.reset();
    weblinkIcon.reset();

    ifont_ttf.reset();
    opensans_ttf.reset();
}

} // namespace res


