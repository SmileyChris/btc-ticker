#pragma once
#include <stdint.h>

namespace display {

void begin();                          // init MAX7219 chain
void clear();                          // zero framebuffer
void update();                         // push framebuffer to hardware
void setIntensity(uint8_t level);      // 0..15

// Knight Rider sweep: call every loop tick with millis(); advances internally.
void knightRiderStep(uint32_t now);

// Set the text to scroll. Copies up to MAX_SCROLL_TEXT chars. Resets scroll
// position to start.
void setScrollText(const char* text);

// Advance scroll by one column at a fixed interval, redraw framebuffer.
void scrollStep(uint32_t now);

}  // namespace display
