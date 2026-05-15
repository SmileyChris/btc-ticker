#include "format.h"
#include <stdio.h>
#include <math.h>
#include <string.h>

static void insertCommas(char* buf) {
    int len = (int)strlen(buf);
    int commas = (len - 1) / 3;
    if (commas <= 0) return;
    int newLen = len + commas;
    buf[newLen] = '\0';
    int src = len - 1;
    int dst = newLen - 1;
    int count = 0;
    while (src >= 0) {
        buf[dst--] = buf[src--];
        if (++count == 3 && src >= 0) {
            buf[dst--] = ',';
            count = 0;
        }
    }
}

void formatPrice(char* out, size_t outSize, double nzd) {
    long rounded = (long)llround(nzd);
    char digits[16];
    snprintf(digits, sizeof(digits), "%ld", rounded);
    insertCommas(digits);
    snprintf(out, outSize, "NZ$\x82%s", digits);  // 0x82 = 1-px narrow space
}

void formatChange(char* out, size_t outSize, double percent) {
    double rounded = round(percent * 10.0) / 10.0;
    if (rounded == 0.0) rounded = 0.0;
    // 0x80 = up arrow, 0x81 = down arrow (custom glyphs in display.cpp).
    char arrow = rounded < 0 ? (char)0x81 : (char)0x80;
    double abs_ = fabs(rounded);
    snprintf(out, outSize, "%c%.1f%%", arrow, abs_);
}

void formatTicker(char* out, size_t outSize, double nzd, double percent) {
    char priceBuf[16];
    char changeBuf[16];
    formatPrice(priceBuf, sizeof(priceBuf), nzd);
    formatChange(changeBuf, sizeof(changeBuf), percent);
    snprintf(out, outSize, "BTC %s  %s   ", priceBuf, changeBuf);
}
