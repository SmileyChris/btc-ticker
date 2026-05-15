#pragma once
#include <stddef.h>

void formatPrice(char* out, size_t outSize, double nzd);
void formatChange(char* out, size_t outSize, double percent);
void formatTicker(char* out, size_t outSize, double nzd, double percent);
