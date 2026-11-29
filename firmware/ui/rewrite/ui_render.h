/* SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 */
#ifndef ERRANT_UI_RENDER_H
#define ERRANT_UI_RENDER_H
#include "ui_controller.h"

#define UI_LCD_WIDTH 240
#define UI_LCD_HEIGHT 320
typedef struct {
    void *context;
    /* Called synchronously, in increasing row order; failures stop the frame. */
    UiResult (*write_row)(void *,uint16_t,const uint16_t *,uint16_t);
} UiDisplay;

UiResult ui_render(UiController *ui,const UiDisplay *display,uint16_t pixels[UI_LCD_WIDTH]);
#endif
