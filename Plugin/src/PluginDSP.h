#pragma once

#include "JuceHeader.h"

#include <algorithm>
using namespace std;

#ifndef _MSC_VER
#pragma GCC diagnostic ignored "-Wshadow"
#endif

#define PARAM_FLOAT(variable, name, minv, maxv, defv) { \
    this->variable = new AudioParameterFloat(#variable, name, float(minv), float(maxv), float(defv)); \
    addParameter(this->variable); \
}

#define PARAM_FLOAT_LOG(variable, name, minv, maxv, defv) { \
    NormalisableRange range(float(minv), float(maxv)); \
    range.setSkewForCentre(float((minv) * sqrt((maxv)/(minv)))); \
    this->variable = new AudioParameterFloat(#variable, name, range, float(defv)); \
    addParameter(this->variable); \
}

#define PARAM_INT(variable, name, minv, maxv, defv) { \
    this->variable = new AudioParameterInt(#variable, name, float(minv), float(maxv), float(defv)); \
    addParameter(this->variable); \
}

#define PARAM_BOOL(variable, name, defv) { \
    this->variable = new AudioParameterBool(#variable, name, defv); \
    addParameter(this->variable); \
}

#define PARAM_CHOICE(variable, name, ...) { \
    this->variable = new AudioParameterChoice(#variable, name,  {__VA_ARGS__}, 0); \
    addParameter(this->variable); \
}

// for parameter rounding
inline double chop(double d) {
    d = round(d * 10000.0) / 10000.0;
    if (fabs(d) < 0.0000000001) d = 0.0;
    if (fabs(d - round(d)) < 0.0000000001) d = round(d);
    return d;
}

class PluginDSP : public AudioProcessor {
public:
    static constexpr int DATA_FORMAT_SCHEMA = 1;
    static constexpr int MAX_BUFFERDEPTH = 64 * 4;
    static constexpr int BUFSIZE_48K = 64;
    static constexpr int MAX_CHAN = 32;

    double holdv[MAX_BUFFERDEPTH]{};
    double buf1[MAX_BUFFERDEPTH]{}, buf2[MAX_BUFFERDEPTH]{};
    double dbuf[MAX_CHAN][MAX_BUFFERDEPTH]{};
    double accu1 = 0.0, accu2 = 0.0, det = 1.0, ar_det = 0.0, ar_tan = 0.0;
    double accu1d = 0.0, accu2d = 0.0;
    double ingain_f = 0.0, outgain_f = 0.0;
    int bptr = 0;

    std::atomic_int openGUIcount = 0;
    static constexpr int NDISPLAYPOINTS = 256;
    int displayPtr = 0, displayCount = 0, displayZoom = 640;
    int displayValidPoints = 0;
    array<double, 4> displayData{};
    array<array<double, 4>, NDISPLAYPOINTS> display{}; // inmin, inmax, outmin, outmax

    PluginDSP()
    // Important: even for a synth, the Input bus should be preserved for the plugin
    // to be able to load and work as AAX
        : AudioProcessor(BusesProperties()
                             .withInput("Input", AudioChannelSet::stereo())
                             .withOutput("Output", AudioChannelSet::stereo())) {

        auto attrdB = AudioParameterFloatAttributes()
            .withStringFromValueFunction([](auto x, auto maxLen) -> String {
                double v = x;
                return String(round(v * 10.0) / 10.0, 1) + "dB";
            })
            .withAutomatable(true)
            .withValueFromStringFunction([](const String &text) -> float {
                String s = text;
                s = s.trim();
                if (s.endsWith("dB")) s = s.dropLastCharacters(2);
                double d = s.getDoubleValue();
                if (std::isnan(d)) return float(d);
                return float(std::clamp(d, -30.0, 0.0));
            })
            .withLabel("dB");

        auto attrms = AudioParameterFloatAttributes()
            .withStringFromValueFunction([](float x, int maxLen) -> String {
                double v = x;
                String text;
                v *= 1000;
                if (v < 10) text = {round(v * 10.0) / 10.0, 1};
                else text = {round(v), 0};
                if (text == "-0.0") text = "0.0";
                return text + "ms";
            })
            .withAutomatable(true)
            .withValueFromStringFunction([](const String &text) -> float {
                String s = text;
                s = s.trim();
                if (s.endsWith("ms")) s = s.dropLastCharacters(2);
                if (s.endsWith("s")) {
                    s = s.dropLastCharacters(1);
                    s = s.trim();
                    return s.getFloatValue();
                }
                double d = s.getDoubleValue();
                if (std::isnan(d)) return float(d);
                return float(std::clamp(d, 1.0, 5000.0) / 1000.0);
            })
            .withLabel("ms");

        auto dbRange = NormalisableRange<float>(
            -30.0, 0.0,
            [](float start, float end, float normalised) {
                double vmin = sqrt(0.001), vmax = 1.0;
                double x = vmin + double(vmax - vmin) * (normalised * normalised);
                return 20 * log10(x);
            },
            [](float start, float end, float value) {
                double vmin = sqrt(0.001), vmax = 1.0;
                double x = pow(10.0, double(value) / 20.0);
                return float(sqrt((x - vmin) / (vmax - vmin)));
            });

        auto msRange = NormalisableRange<float>(
            0.001, 5.0,
            [](float start, float end, float normalised) {
                return float(double(start) * pow(double(end) / double(start), double(normalised)));
            },
            [](float start, float end, float value) {
                double invDstart = 1.0 / double(start);
                return float(log(double(value) * invDstart) / log(double(end) * invDstart));
            });

        msRange.interval = 0.0;
        dbRange.interval = 0.1;

        this->thresh = new AudioParameterFloat("thresh", "Threshold", dbRange, 0.0, attrdB);
        this->ceiling = new AudioParameterFloat("ceiling", "Ceiling", dbRange, 0.0, attrdB);
        this->release = new AudioParameterFloat("release", "Release", msRange, 0.2, attrms);
        this->adaptRelease = new AudioParameterBool("adaptRelease", "A.Release", true);

        addParameter(this->thresh);
        addParameter(this->ceiling);
        addParameter(this->release);
        addParameter(this->adaptRelease);

        setLatencySamples(64);
    }

    void reset() override {
        accu1 = 0;
        accu2 = 0;
        accu1d = 0;
        accu2d = 0;
        bptr = 0;

        memset(buf1, 0, sizeof(buf1));
        memset(buf2, 0, sizeof(buf2));
        memset(dbuf, 0, sizeof(dbuf));

        int t;
        for (t = 0; t < MAX_BUFFERDEPTH; t++)
            holdv[t] = 0.001;

        det = 1.0;

        ar_det = 1.0;
        ar_tan = 1.0;

        ingain_f = -1;
        outgain_f = -1;
    }

    void prepareToPlay(double, int) override {
        reset();
        setLatencySamples(64);
    }

    void releaseResources() override {}

    void processBlock(AudioBuffer<float> &buffer, MidiBuffer &midi) override;

    void processBlock(AudioBuffer<double> &buffer, MidiBuffer &) override;

    bool supportsDoublePrecisionProcessing() const override { return true; }

    AudioProcessorEditor *createEditor() override;

    bool hasEditor() const override { return true; }


    const String getName() const override { return "W1 Limiter"; } // NOLINT(readability-const-return-type)

    bool acceptsMidi() const override { return false; }

    bool producesMidi() const override { return false; }

    double getTailLengthSeconds() const override { return 0; }

    int getNumPrograms() override { return 1; }

    int getCurrentProgram() override { return 0; }

    void setCurrentProgram(int) override {}

    const String getProgramName(int) override { return "None"; } // NOLINT(readability-const-return-type)

    void changeProgramName(int, const String &) override {}

    void getStateInformation(MemoryBlock &destData) override {
        MemoryOutputStream mo(destData, true);

        auto *obj = new DynamicObject();
        obj->setProperty("schema", DATA_FORMAT_SCHEMA);

        for (const auto *p_: getParameters()) {
            const auto *p = static_cast<const AudioProcessorParameterWithID *>(p_); // NOLINT(cppcoreguidelines-pro-type-static-cast-downcast)
            const auto *pf = dynamic_cast<const AudioParameterFloat *>(p);
            const auto *pb = dynamic_cast<const AudioParameterBool *>(p);
            const auto *pi = dynamic_cast<const AudioParameterInt *>(p);
            const auto *pc = dynamic_cast<const AudioParameterChoice *>(p);
            if (pf)
                obj->setProperty(p->paramID, chop(*pf));
            else if (pc)
                obj->setProperty(p->paramID, pc->getIndex());
            else if (pb)
                obj->setProperty(p->paramID, bool(*pb));
            else if (pi)
                obj->setProperty(p->paramID, int(*pi));
            else
                obj->setProperty(p->paramID, p->getValue());
        }

        var json(obj);
        mo.writeText(JSON::toString(json), false, false, "\n");
    }

    bool legacyLoad0(const unsigned char *data, int size);
    bool legacyLoad1(const unsigned char *data, int size);

    void setStateInformation(const void *data, int sizeInBytes) override;

    bool isBusesLayoutSupported(const BusesLayout &layouts) const override {
        const auto &mainInLayout = layouts.getChannelSet(true, 0);
        const auto &mainOutLayout = layouts.getChannelSet(false, 0);

        // requires an output
        if (mainOutLayout.isDisabled()) return false;

        // only support mono and stereo
        if (mainOutLayout.size() > 2) return false;

#if !JucePlugin_IsSynth
        // requires an input
        if (mainInLayout.isDisabled()) return false;

        // support inch = noutch only
        if (mainInLayout != mainOutLayout) return false;
#endif

        return true;
    }

protected:
    template<bool adaptRel, int numChan, bool hasGUIopen>
    void doProcess(AudioBuffer<double> &buffer, int nch);

private:
    AudioBuffer<double> doubleProxy;

    AudioParameterFloat *thresh, *ceiling, *release;
    AudioParameterBool *adaptRelease;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginDSP)

    friend class PluginGUI;
};
