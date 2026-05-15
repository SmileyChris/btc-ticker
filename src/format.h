#pragma once
#include <stddef.h>

void formatPrice(char* out, size_t outSize, double usd);
void formatChange(char* out, size_t outSize, double percent);
void formatTicker(char* out, size_t outSize, double usd, double percent);
