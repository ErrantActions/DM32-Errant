/* SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 */
#ifndef ERRANT_UI_INPUT_H
#define ERRANT_UI_INPUT_H
#include "ui_core.h"

typedef enum { UI_INPUT_NONE, UI_INPUT_KEY, UI_INPUT_HOME, UI_INPUT_AUX1, UI_INPUT_AUX2 } UiInputKind;
typedef struct {
    UiInputKind kind;
    UiKey key;
} UiInputEvent;
typedef struct {
    uint32_t back_at;
    uint8_t candidate, confirmed, samples;
    bool home_sent;
    UiInputEvent queued;
} UiInput;

void ui_input_begin(UiInput *input);
UiResult ui_input_scan(UiInput *input,uint8_t raw,uint32_t now,UiInputEvent *event);
#endif
