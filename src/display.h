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
// position to start. Use for immediate swaps (boot, initial placeholder).
void setScrollText(const char* text);

// Queue text to replace the current scrolling text at the next wrap point
// (i.e. once the current message has fully scrolled off the left edge).
// Smoother for periodic refreshes than setScrollText. If nothing is currently
// scrolling, behaves like setScrollText.
void queueScrollText(const char* text);

// Advance scroll by one column at a fixed interval, redraw framebuffer.
void scrollStep(uint32_t now);

// Show/hide the 3x3 inverted-rotating spinner overlay in the top-right corner.
void setSpinnerActive(bool active);

// Advance spinner rotation; safe to call every loop tick. No-op if inactive.
void spinnerStep(uint32_t now);

// Draw spinner pixels onto the current framebuffer. Call AFTER scrollStep
// and BEFORE display::update() to overlay the spinner on top of the text.
void drawSpinnerOverlay();

// True if queueScrollText has stored text that hasn't yet been swapped in.
bool hasPendingSwap();

// True if there is a pending swap AND the current text's first half has
// already scrolled off the left edge.
bool pendingPastHalf();

// Set or queue ticker text with an optional weekly sparkline appended after
// the price text. The combined buffer scrolls continuously:
// price text → gap → "Wkly" sparkline → gap → (wrap).
// Pass sparklineCount=0 for price-only (no sparkline).
void setTickerText(const char* priceText,
                   const float* sparklinePrices,
                   uint8_t sparklineCount);
void queueTickerText(const char* priceText,
                     const float* sparklinePrices,
                     uint8_t sparklineCount);

}  // namespace display
