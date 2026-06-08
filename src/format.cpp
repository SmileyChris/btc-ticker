#include "format.h"
#include <stdio.h>
#include <math.h>

void formatChange(char* out, size_t outSize, double percent) {
    double rounded = round(percent * 10.0) / 10.0;
    if (rounded == 0.0) rounded = 0.0;
    // 0x80 = up arrow, 0x81 = down arrow (custom glyphs in display.cpp).
    char arrow = rounded < 0 ? (char)0x81 : (char)0x80;
    double abs_ = fabs(rounded);
    snprintf(out, outSize, "%c%.1f%%", arrow, abs_);
}

void formatTicker(char* out, size_t outSize, double nzd, double usd, double percent) {
    char changeBuf[16];
    formatChange(changeBuf, sizeof(changeBuf), percent);
    long nzdK = (long)llround(nzd / 1000.0);
    long usdK = (long)llround(usd / 1000.0);
    // 0x82 = 1-px narrow space between currency prefix / number / unit.
    snprintf(out, outSize, "BTC 24h %s  NZ$\x82%ld\x82k   USD\x82%ld\x82k",
             changeBuf, nzdK, usdK);
}
