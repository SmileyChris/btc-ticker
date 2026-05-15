#pragma once
#include <stddef.h>

void formatChange(char* out, size_t outSize, double percent);
void formatTicker(char* out, size_t outSize, double nzd, double usd, double percent);
