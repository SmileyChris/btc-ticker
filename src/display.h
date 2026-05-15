#pragma once
#include <stdint.h>

namespace display {

void begin();                          // init MAX7219 chain
void clear();                          // zero framebuffer
void update();                         // push framebuffer to hardware
void setIntensity(uint8_t level);      // 0..15

// Knight Rider sweep: call every loop tick with millis(); advances internally.
void knightRiderStep(uint32_t now);

}  // namespace display
