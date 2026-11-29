/* SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 */
#ifndef ERRANT_UI_CORE_H
#define ERRANT_UI_CORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define UI_TEXT_MAX 143
#define UI_STACK_MAX 16

typedef enum {
    UI_OK, UI_CHANGED, UI_ACCEPTED, UI_CANCELLED, UI_NEEDS_CONFIRMATION,
    UI_INVALID, UI_FULL, UI_STACK_FULL, UI_BACKEND_FAILED, UI_PENDING,
    UI_CONFLICT, UI_COMMIT_UNCERTAIN
} UiResult;
typedef enum { UI_TEXT, UI_UNSIGNED, UI_FIXED, UI_CHOICE } UiFieldKind;
typedef enum {
    UI_UP, UI_DOWN, UI_LEFT, UI_RIGHT, UI_OK_KEY, UI_BACK_KEY, UI_STAR, UI_HASH,
    UI_DIGIT_0, UI_DIGIT_1, UI_DIGIT_2, UI_DIGIT_3, UI_DIGIT_4,
    UI_DIGIT_5, UI_DIGIT_6, UI_DIGIT_7, UI_DIGIT_8, UI_DIGIT_9
} UiKey;
typedef struct {
    UiFieldKind kind;
    uint32_t minimum, maximum;
    uint16_t text_minimum, text_maximum, choices;
    uint8_t decimals;
} UiField;
typedef struct {
    uint32_t number;
    char text[UI_TEXT_MAX+1];
} UiValue;
typedef struct {
    UiField field;
    UiValue original;
    char text[UI_TEXT_MAX+1];
    uint32_t tap_at;
    uint16_t length, cursor, choice;
    uint8_t input_mode, tap_digit, tap_index;
    bool tap_pending;
} UiEditor;

UiResult ui_editor_begin(UiEditor *editor,const UiField *field,const UiValue *value);
UiResult ui_editor_key(UiEditor *editor,UiKey key,uint32_t now);
void ui_editor_tick(UiEditor *editor,uint32_t now);
UiResult ui_editor_value(const UiEditor *editor,UiValue *value);

typedef struct {
    uint16_t screen, entity, focus, top;
} UiFrame;
typedef struct {
    void *context;
    UiResult (*commit)(void *context);
    UiResult (*discard)(void *context);
} UiTransaction;
typedef struct {
    UiFrame frames[UI_STACK_MAX];
    UiTransaction transaction;
    uint8_t depth;
    bool dirty, confirmation, leaving_home;
} UiNavigation;
typedef enum { UI_KEEP_EDITING, UI_SAVE_CHANGES, UI_DISCARD_CHANGES } UiLeaveChoice;

void ui_navigation_begin(UiNavigation *nav,uint16_t home,UiTransaction transaction);
UiResult ui_navigation_push(UiNavigation *nav,uint16_t screen,uint16_t entity);
UiResult ui_navigation_focus(UiNavigation *nav,int delta,uint16_t count);
UiResult ui_navigation_leave(UiNavigation *nav,bool home);
UiResult ui_navigation_resolve(UiNavigation *nav,UiLeaveChoice choice);
const UiFrame *ui_navigation_frame(const UiNavigation *nav);

#endif
