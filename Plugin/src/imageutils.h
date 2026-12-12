// SPDX-License-Identifier: Zlib
// Copyright (c)2020 by George Yohng

#pragma once

#include "JuceHeader.h"

template<int blurShift, bool enhanceContrast>
inline void blurImage(Image &img) {
    if (!img.isValid() || !img.getWidth() || !img.getHeight()) return;
    img = img.convertedToFormat(Image::ARGB);
    Image::BitmapData bm(img, 0, 0, img.getWidth(), img.getHeight(), Image::BitmapData::readWrite);
    int h = img.getHeight();
    int w = img.getWidth();
    for (int y = 0; y < h; y++) {
        for (int c = 0; c < 4; c++) {
            uint8 *p = bm.getLinePointer(y) + c;
            int s = p[0] << 16;
            for (int x = 0; x < w; x++, p += 4) {
                int px = int(p[0]) << 16;
                s += (px - s) >> blurShift;
                p[0] = s >> 16;
            }

            p -= 4;
            for (int x = 0; x < w; x++, p -= 4) {
                int px = int(p[0]) << 16;
                s += (px - s) >> blurShift;
                p[0] = s >> 16;
            }
        }
    }

    for (int x = 0; x < w; x++) {
        for (int c = 0; c < 4; c++) {
            uint8 *p = bm.getPixelPointer(x, 0) + c;
            int incr = int(bm.getPixelPointer(x, 1) - bm.getPixelPointer(x, 0));
            int s = p[0] << 16;
            for (int y = 0; y < h; y++, p += incr) {
                int px = int(p[0]) << 16;
                s += (px - s) >> blurShift;
                p[0] = s >> 16;
            }

            p -= incr;
            for (int y = 0; y < h; y++, p -= incr) {
                int px = int(p[0]) << 16;
                s += (px - s) >> blurShift;
                if (enhanceContrast) {
                    px = s >> 8;
                    px = ((((98304 - px) >> 7) * px >> 16) * px >> 16); // sine clamp
                    p[0] = jlimit(0, 255, px);
                } else {
                    p[0] = s >> 16;
                }
            }
        }
    }
} // blurImage

template<bool cropTransparent=false>
static Image amplifyImage(Image img, double factor) {
    if (img.isNull()) return img;
    img = img.createCopy();
    img = img.convertedToFormat(Image::ARGB);
    {
        Image::BitmapData data(img, Image::BitmapData::readWrite);

        auto ifactor = unsigned(factor * 65536);
        int h = img.getHeight();
        int w = img.getWidth();

        for (int y = 0; y < h; y++) {
            unsigned char *p = data.getLinePointer(y);
            for (int x = 0; x < w; x++) {
                if (cropTransparent) {
                    if (p[3] != 255) {
                        p[0] = 0;
                        p[1] = 0;
                        p[2] = 0;
                        p[3] = 0;
                        p += 4;
                        continue;
                    }
                }
                p[0] = (unsigned char) std::min(unsigned(p[0]) * ifactor >> 16, 255U);
                p[1] = (unsigned char) std::min(unsigned(p[1]) * ifactor >> 16, 255U);
                p[2] = (unsigned char) std::min(unsigned(p[2]) * ifactor >> 16, 255U);
                //p[3] = (unsigned char) min(unsigned(p[3]) * ifactor >> 16, 255U);
                p += 4;
            }
        }
    }
    return img;
}
