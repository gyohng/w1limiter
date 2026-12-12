#include "PluginDSP.h"
#include "PluginGUI.h"
#include <string>
#include <string_view>
using std::string, std::string_view;

template<typename T>
inline T clipOutput(T x) {
    return std::clamp(x, T(-0.9999998), T(0.9999998));
}

template<typename T>
inline T sqr(T x) {
    return x * x;
}

template<bool adaptRel, int numChan, bool hasGUIopen>
void PluginDSP::doProcess(AudioBuffer<double> &buffer, int nch) {
    if (numChan >= 0) nch = numChan;

    double thresh = pow(10.0, this->thresh->get() * (1.0 / 20.0));
    double ceiling = pow(10.0, this->ceiling->get() * (1.0 / 20.0));
    double release = this->release->get();

    double ingain = 1.0 / double(thresh);
    double outgain = double(ceiling) / (1026.0 * double(thresh)); // 1026.0 - correction for accu1/accu2 filters
    double coeff = 0.0, coeff2x = 0.0;

    // hopefully compiler is smart enough to collapse this (update: it is not)
    //const double ub1 = (sqrt(sqrt(44100.0)) - sqrt(sqrt(2.0))) / sqrt(sqrt(44100.0));
    constexpr double ub1 = 0.917936912701174;

    coeff = pow(0.1, 1.0 / (release * getSampleRate()));

    if (adaptRel)
        coeff2x = pow(0.1, 1.0 / (release * 2 * getSampleRate()));

    int bptr = this->bptr;

    double det = this->det,
        accu1 = this->accu1,
        accu1d = this->accu1d,
        accu2 = this->accu2,
        accu2d = this->accu2d;

    double ingain_f = this->ingain_f,
        outgain_f = this->outgain_f;

    if (ingain_f < 0) ingain_f = ingain;
    if (outgain_f < 0) outgain_f = outgain;

    double *buf[numChan < 0 ? MAX_CHAN : numChan];

    for (int i = 0; i < nch; i++)
        buf[i] = buffer.getWritePointer(i);

    double *bufL = buf[0], *bufR = numChan == 2 ? buf[1] : buf[0];

    if (fabs(ingain_f - ingain) < 0.0001) ingain_f = ingain;
    if (fabs(outgain_f - outgain) < 0.0001) outgain_f = outgain;

    int sz = buffer.getNumSamples();

    array<double, 4> dispD{};
    int dispCount{}, dispZoom{};
    double dispMulFactor = 1.0;

    if (hasGUIopen) {
        dispD = displayData;
        dispCount = displayCount;
        dispZoom = displayZoom;
        dispMulFactor = thresh / ceiling;
    }

    for (int t = 0; t < sz; t++) {
        ingain_f = ingain_f + (-ingain_f + ingain) * 0.001;
        outgain_f = outgain_f + (-outgain_f + outgain) * 0.001;

        double g;

        if (numChan == 1) { // mono
            g = fabs(bufL[t]);
            if (hasGUIopen) {
                dispD[0] = std::min(dispD[0], bufL[t]);
                dispD[1] = std::max(dispD[1], bufL[t]);
            }
        } else if (numChan == 2) { // stereo
            g = std::max(fabs(bufL[t]), fabs(bufR[t]));
            if (hasGUIopen) {
                dispD[0] = std::min(std::min(dispD[0], bufL[t]), bufR[t]);
                dispD[1] = std::max(std::max(dispD[1], bufL[t]), bufR[t]);
            }
        } else { // generic
            g = fabs(buf[0][t]);
            for (int i = 1; i < nch; i++)
                g = std::max(g, fabs(buf[i][t]));

            if (hasGUIopen) {
                for (int i = 0; i < nch; i++) {
                    auto s = buf[i][t];
                    dispD[0] = std::min(dispD[0], s);
                    dispD[1] = std::max(dispD[1], s);
                }
            }
        }

        for (int j = 0; j < 6; j++) {
            int mask = (1 << j) - 1;
            int off = mask + (bptr & mask);
            double tt = holdv[off];
            holdv[off] = g;
            if (tt > g) g = tt;
        }

        g *= ingain_f;
        if (g < 1.0) g = 1.0;

        g = 1.0 / g;

        if (adaptRel) {
            if (det >= g)
                det = g + (-g + det) * coeff;   // attack
            else
                det = g + (-g + det) * coeff2x; // decay
        } else {
            if (det >= g)
                det = g;
            else
                det = g + (-g + det) * coeff; // decay
        }

        if (g > det) g = det;

        if (adaptRel) {
            if (ar_det >= g)
                ar_det = g;
            else
                ar_det = g + (-g + ar_det) * ar_tan;

            double gd = (det * 2.0 - ar_det) + 0.004;

            if (gd > 1.0) gd = 1.0; else if (gd < 0) gd = 0;


            // interpolation of the approximate formula used in waves tangent calculation

            ar_tan = (ar_det > ub1 ? exp(-1.0) : exp((-2.0 / 44100) / sqr(sqr(ar_det + (0.004 - 1.0))))) *

                     (gd < 0.7 ? 1. + gd * (-0.00010578306782094322 +
                                            (0.0013662739998615394 - 0.004407023651479457 * gd) * gd) :
                      1.2168060951562498 - 0.31103182593749973 * gd);

            g = ar_det;
        }

        if (!bptr) {
            accu1d = 0.0;
            accu2d = 0.0;
        }

        //g2=accu2*outgain_f; // here without bug

        accu1 -= buf1[(bptr - 38) & (BUFSIZE_48K - 1)];
        accu1 += g;
        accu1d += g;
        buf1[bptr] = g;

        if (bptr == (38 - 1)) accu1 = accu1d; // safety against drift

        accu2 -= buf2[(bptr - 27) & (BUFSIZE_48K - 1)];
        accu2 += accu1;
        accu2d += accu1;
        buf2[bptr] = accu1;

        if (bptr == (27 - 1)) accu2 = accu2d; // safety against drift

        double g2 = accu2 * outgain_f; // here with waves bug

        if (numChan == 1) { // mono
            double l = dbuf[0][bptr];
            dbuf[0][bptr] = double(bufL[t]);
            bufL[t] = clipOutput(l * g2);

            if (hasGUIopen) {
                dispD[2] = std::min(dispD[2], bufL[t]);
                dispD[3] = std::max(dispD[3], bufL[t]);
            }
        } else if (numChan == 2) { // stereo
            double l = dbuf[0][bptr];
            dbuf[0][bptr] = double(bufL[t]);
            double r = dbuf[1][bptr];
            dbuf[1][bptr] = double(bufR[t]);
            bufL[t] = clipOutput(l * g2);
            bufR[t] = clipOutput(r * g2);

            if (hasGUIopen) {
                dispD[2] = std::min(std::min(dispD[2], bufL[t]), bufR[t]);
                dispD[3] = std::max(std::max(dispD[3], bufL[t]), bufR[t]);
            }
        } else { // generic
            for (int i = 0; i < nch; i++) {
                double x = dbuf[i][bptr];
                dbuf[i][bptr] = double(buf[i][t]);
                buf[i][t] = clipOutput(x * g2);
            }
            if (hasGUIopen) {
                for (int i = 0; i < nch; i++) {
                    auto s = buf[i][t];
                    dispD[2] = std::min(dispD[2], s);
                    dispD[3] = std::max(dispD[3], s);
                }
            }
        }

        if (hasGUIopen) {
            dispCount++;
            if (dispCount >= dispZoom) {
                display[displayPtr] = {dispD[0], dispD[1], dispD[2] * dispMulFactor, dispD[3] * dispMulFactor};
                displayPtr = (displayPtr + 1) % NDISPLAYPOINTS;
                dispCount = 0;
                dispD = {0, 0, 0, 0};
                if (displayValidPoints < NDISPLAYPOINTS)
                    displayValidPoints++;
            }
        }

        bptr = (bptr + 1) & (BUFSIZE_48K - 1);
    }

    if (hasGUIopen) {
        displayData = dispD;
        displayCount = dispCount;
    }

    this->bptr = bptr;
    this->det = det;
    this->accu1 = accu1;
    this->accu1d = accu1d;
    this->accu2 = accu2;
    this->accu2d = accu2d;

    this->ingain_f = ingain_f;
    this->outgain_f = outgain_f;
}


void PluginDSP::processBlock(AudioBuffer<double> &buffer, MidiBuffer &) {
//    const double th = Decibels::decibelsToGain(double(*thresh));
//    const double invThresh = 1.0 / th;
//    const double outGain = invThresh * Decibels::decibelsToGain(double(*ceiling));
//
//    const double attackCoeff = 1.0 - pow(0.1, 1000.0 / (*attack * getSampleRate()));
//    const double releaseCoeff = 1.0 - pow(0.1, 1000.0 / (*release * getSampleRate()));
//    const int holdSamples = int(*hold * getSampleRate() / 1000.0);
//
//    auto *sampL = buffer.getWritePointer(0);
//    auto *sampR = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : sampL;

//    const auto numSamples = buffer.getNumSamples();

    int nChan = buffer.getNumChannels();
    if (nChan > MAX_CHAN) nChan = MAX_CHAN;

    if (openGUIcount) {
        if (adaptRelease->get()) {
            switch (nChan) {
                case 1:
                    return doProcess<true, 1, true>(buffer, nChan);
                case 2:
                    return doProcess<true, 2, true>(buffer, nChan);
                case 4:
                    return doProcess<true, 4, true>(buffer, nChan);
                case 8:
                    return doProcess<true, 8, true>(buffer, nChan);
                default:
                    return doProcess<true, -1, true>(buffer, nChan);
            }
        } else {
            switch (nChan) {
                case 1:
                    return doProcess<false, 1, true>(buffer, nChan);
                case 2:
                    return doProcess<false, 2, true>(buffer, nChan);
                case 4:
                    return doProcess<false, 4, true>(buffer, nChan);
                case 8:
                    return doProcess<false, 8, true>(buffer, nChan);
                default:
                    return doProcess<false, -1, true>(buffer, nChan);
            }
        }
    } else {
        displayValidPoints = 0;
        if (adaptRelease->get()) {
            switch (nChan) {
                case 1:
                    return doProcess<true, 1, false>(buffer, nChan);
                case 2:
                    return doProcess<true, 2, false>(buffer, nChan);
                case 4:
                    return doProcess<true, 4, false>(buffer, nChan);
                case 8:
                    return doProcess<true, 8, false>(buffer, nChan);
                default:
                    return doProcess<true, -1, false>(buffer, nChan);
            }
        } else {
            switch (nChan) {
                case 1:
                    return doProcess<false, 1, false>(buffer, nChan);
                case 2:
                    return doProcess<false, 2, false>(buffer, nChan);
                case 4:
                    return doProcess<false, 4, false>(buffer, nChan);
                case 8:
                    return doProcess<false, 8, false>(buffer, nChan);
                default:
                    return doProcess<false, -1, false>(buffer, nChan);
            }
        }
    }
}

void PluginDSP::processBlock(AudioBuffer<float> &buffer, MidiBuffer &midi) {
    if (doubleProxy.getNumChannels() != buffer.getNumChannels() ||
        doubleProxy.getNumSamples() != buffer.getNumSamples()) {
        doubleProxy = AudioBuffer<double>(buffer.getNumChannels(), buffer.getNumSamples());
    }

    auto numChannels = buffer.getNumChannels();
    auto numSamples = buffer.getNumSamples();

    for (int i = 0; i < numChannels; i++) {
        const auto *r = buffer.getReadPointer(i);
        double *w = doubleProxy.getWritePointer(i);
        for (int j = 0; j < numSamples; j++)
            w[j] = r[j];
    }

    processBlock(doubleProxy, midi);

    for (int i = 0; i < numChannels; i++) {
        auto *w = buffer.getWritePointer(i);
        const double *r = doubleProxy.getReadPointer(i);
        for (int j = 0; j < numSamples; j++)
            w[j] = float(r[j]);
    }
}

AudioProcessorEditor *PluginDSP::createEditor() {
    return new PluginGUI(*this);
}


bool PluginDSP::legacyLoad1(const unsigned char *buf, int size) {
    if (!buf || size <= 4) return false;
    unsigned tag = *(unsigned *) buf;
    if ((tag & 0x80FFF000) != 0x80000000 && tag != 0x4B6E6343)
        return false;

    int bufSize = size;
    const char *origBuf = (const char *) buf;

    {
        unsigned int magic = *(unsigned int *) buf;
        if (magic == 0x4B6E6343) {
            while (bufSize >= 4) {
                unsigned v = *(unsigned int *) buf;
                if ((v & 0xFFFFFFE0) == 0x81000000) break;
                buf++;
                bufSize--;
            }
            if (bufSize < 4) return false;
        }
    }

    auto setLegacyParamValue = [this](string_view paramName, float x) -> bool {
        if (paramName == "thresh") {
            double a = sqrt(0.001), b = 1.0;
            double v = a + (-a + b) * (x * x);
            if (v < a) v = a;
            *thresh = float(20.0 * log10(v));
        } else if (paramName == "ceiling") {
            double a = sqrt(0.001), b = 1.0;
            double v = a + (-a + b) * (x * x);
            if (v < a) v = a;
            *ceiling = float(20.0 * log10(v));
        } else if (paramName == "release") {
            //*p_velcurve = p_velcurve->convertFrom0to1(value);
            double v = 0.001 * pow(5.0 / 0.001, std::clamp(double(x), 0.0, 1.0));
            *release = float(v);
        } else if (paramName == "adaptRelease") {
            *adaptRelease = (x >= 0.5f);
        } else
            return false;
        return true;
    };

    auto triggerLegacyExtension = [this](string_view extensionName, void *data, int dataSize) -> bool {
        return true;
    };

#pragma clang diagnostic push
#pragma ide diagnostic ignored "LocalValueEscapesScope"

    for (;;) {
        if (bufSize < sizeof(unsigned)) return -1; // error
        unsigned xid = *(unsigned *) buf;
        int payloadLen = int(xid & 0xFFFFFF);

        buf += sizeof(unsigned);
        bufSize -= sizeof(unsigned);
        if (bufSize < payloadLen) return -1; // error

        if (xid == 0x80000000) {
            break;
        } else if ((unsigned char) (xid >> 24) == 0x81) {
            if (payloadLen >= (sizeof(float) + 1)) {
                auto paramName = string((const char *) buf, payloadLen - sizeof(float) - 1);
                while (!paramName.empty() && paramName.ends_with(char(0)))
                    paramName = paramName.substr(0, paramName.length() - 1);
                float val = *(float *) (buf + payloadLen - sizeof(float));
                if (!setLegacyParamValue(paramName, val))
                    return false; // error
            }
        } else if ((unsigned char) (xid >> 24) == 0x82) {
            int slen = (int) strlen((const char *) buf) + 1;
            auto extensionName = string((const char *) buf, slen - 1);

            while (slen & 3) slen++;

            const char *data = (const char *) buf + slen;
            int datalen = payloadLen - slen;

            if (!triggerLegacyExtension(extensionName.c_str(), (void *) data, datalen))
                return false; // error
        }

        buf += payloadLen;
        bufSize -= payloadLen;
    }
#pragma clang diagnostic pop

    return true;
}

bool PluginDSP::legacyLoad0(const unsigned char *data, int size) {
    typedef int int32_LE;
    typedef float float_LE;
    if ((!data) || (size <= 4)) return true;

    if ((data[0] == 0x15) || (data[0] == 0xFF) || (data[0] == 0x00)) {
        if (data[0] == 0x15) {
            enum {
                UNKNOWN, DUMMY, PRESET, PRESET_END, MIDI,
                AUTOMATION_INT, AUTOMATION_FLOAT, BINARY, TEXTMARK,
                BPM_CHANGE, BYPASS_SET, SYNC, PRESET_UID, SYSRESET,
                EXTENSION
            };

            const unsigned char *ptr;

            for (; size >= 4;) {
                int csz = *(int32_LE *) data;
                if ((csz > 256) || (csz < 0)) return false; // invalid preset

                data += 4;
                ptr = data;
                data += csz;
                size -= 4;
                size -= csz;
                if (size < 0) return false; // size exceeded too fast (corrupt)
                if (csz < 4) continue;

                ptr += 8; // skip samplestamp

                int type = *(int32_LE *) ptr;
                ptr += 4; // type
                int isz = *(int32_LE *) ptr;
                ptr += 4; // size

                ptr += 4; // skip stored

                if (type == PRESET_UID) {
                    if (strncmp((const char *) ptr, "yohng-w1limiter-1", 17) != 0)
                        return false;  // corrupt
                } else if (type == AUTOMATION_FLOAT) {
                    int paramIdx = *(int32_LE *) ptr;
                    ptr += 4; // param index
                    float val = *(float_LE *) ptr;
                    ptr += 4; // value

                    switch (paramIdx) {
                        case 0: {
                            auto x = std::clamp(double(val), 0.0, 1.0);
                            double a = sqrt(0.001), b = 1.0;
                            double v = a + (-a + b) * (x * x);
                            if (v < a) v = a;
                            *thresh = float(20.0 * log10(v));
                            break;
                        }
                        case 1: { //SETPARAM(ceiling, val);
                            auto x = std::clamp(double(val), 0.0, 1.0);
                            double a = sqrt(0.001), b = 1.0;
                            double v = a + (-a + b) * (x * x);
                            if (v < a) v = a;
                            *ceiling = float(20.0 * log10(v));
                            break;
                        }
                        case 2: {                             //SETPARAM(release, val);
                            double v = 0.001 * pow(5.0 / 0.001, std::clamp(double(val), 0.0, 1.0));
                            *release = float(v);
                            break;
                        }
                        default:;
                    }
                } else if (type == AUTOMATION_INT) {
                    int paramIdx = *(int32_LE *) ptr;
                    ptr += 4; // param index
                    int val = *(int32_LE *) ptr;
                    ptr += 4; // value

                    /*
                    switch (paramIdx) {
                        // case 5: limiterOn = !!val; break;
                        // case 6: useSympathetic = !!val; break;
                        // case 7: cpuIntensive = !!val; break;
                    }
                    */
                } else if (type == EXTENSION) {
                    /*
                    const char *extname=ptr; ptr+=64;

                    int         extSize = *(int32_LE *)ptr; ptr+=4; // param index
                    const char *extData = ptr;

                    if (strcmp(extname,"loadbank_name")==0)
                    {
                        extension("loadBank",(void*)extData,extSize,EXT_READONLY);
                    }else
                    if (strcmp(extname,"loadpatch")==0)
                    {
                        extension("loadPatch",(void*)extData,extSize,EXT_READONLY);
                    }
                    */
                }
            }

            return true;
        }
        return false;
    }

    if (((unsigned char) data[3]) != 0x81) return false;
    return true;
}

void PluginDSP::setStateInformation(const void *data, int sizeInBytes) {
    auto triggerHostUpdate = [this]() {
        updateHostDisplay(
            ChangeDetails{}
                .withParameterInfoChanged(true)
                .withProgramChanged(true)
        );
    };

    String pstr = String::fromUTF8((const char *) data, sizeInBytes);
    var json;
    if (pstr.isEmpty() || !pstr.startsWithChar('{') || JSON::parse(pstr, json).failed()) {
        if (legacyLoad1((const unsigned char *) data, sizeInBytes))
            return triggerHostUpdate();
        if (legacyLoad0((const unsigned char *) data, sizeInBytes))
            return triggerHostUpdate();
        return triggerHostUpdate();
    }

    auto schema = int(json.getProperty("schema", 0));
    if (schema > DATA_FORMAT_SCHEMA) {
        NativeMessageBox::showMessageBoxAsync(
            AlertWindow::AlertIconType::WarningIcon,
            getName(),
            TRANS(
                "The project was saved with a newer version of this plugin.\n"
                "The data might not load correctly and might lose elements upon saving\n"));

        // potentially fail to load altogether if the plugin is not compatible with the new format
        //return;
    }

    for (auto *p_: getParameters()) {
        auto *p = static_cast<AudioProcessorParameterWithID *>(p_); // NOLINT(cppcoreguidelines-pro-type-static-cast-downcast)
        auto *pf = dynamic_cast<AudioParameterFloat *>(p);
        auto *pb = dynamic_cast<AudioParameterBool *>(p);
        auto *pi = dynamic_cast<AudioParameterInt *>(p);
        auto *pc = dynamic_cast<AudioParameterChoice *>(p);
        if (pf)
            *pf = json.getProperty(p->paramID, double(*pf));
        else if (pc)
            *pc = json.getProperty(p->paramID, int(pc->getIndex()));
        else if (pb)
            *pb = json.getProperty(p->paramID, bool(*pb));
        else if (pi)
            *pi = json.getProperty(p->paramID, int(*pi));
        else
            p->setValueNotifyingHost(json.getProperty(p->paramID, p->getValue()));
    }
    
    triggerHostUpdate();
}

AudioProcessor *JUCE_CALLTYPE createPluginFilter() {
    return new PluginDSP();
}

