/* SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 */
#ifndef ERRANT_UI_CONTROLLER_H
#define ERRANT_UI_CONTROLLER_H
#include "ui_input.h"
#include "ui_routes.h"
#define UI_BODY_COLUMNS 35
#define UI_BODY_ROWS 11

typedef enum { UI_PAGE_LIST, UI_PAGE_FIELD, UI_PAGE_INFO, UI_PAGE_ACTION } UiPageKind;
typedef struct {
    UiPageKind kind;
    const char *title, *body;
    uint16_t count;
    uint8_t columns;
    UiField field;
    UiValue value;
} UiPage;
typedef struct {
    const char *label;
    const char *value, *detail;
    uint16_t route, entity;
} UiRow;
typedef struct {
    void *context;
    const UiBinding *bindings;
    size_t binding_count;
    /* Reads are side-effect free; their strings stay valid across reads until a mutating call.
       Only stage/commit/discard/actions may return UI_PENDING. Choice rows provide labels too. */
    UiResult (*describe)(void *,uint16_t,uint16_t,UiPage *);
    UiResult (*row)(void *,uint16_t,uint16_t,uint16_t,UiRow *);
    UiResult (*stage)(void *,uint16_t,uint16_t,const UiValue *);
    UiResult (*commit)(void *);
    UiResult (*discard)(void *);
    UiResult (*poll)(void *);
    UiResult (*select_receiver)(void *,uint8_t);
    UiResult (*tune)(void *,int);
} UiServices;
typedef enum { UI_BROWSE, UI_EDIT, UI_CONFIRM, UI_WAIT } UiControllerMode;
typedef struct {
    UiServices services;
    UiNavigation navigation;
    UiInput input;
    UiEditor editor;
    UiPage page;
    UiControllerMode mode;
    UiResult error;
    uint8_t confirmation_focus, pending_operation;
    bool ready, editing, confirmation_field, confirmation_staged;
} UiController;

UiResult ui_controller_begin(UiController *ui,const UiServices *services);
UiResult ui_controller_key(UiController *ui,UiKey key,uint32_t now);
UiResult ui_controller_scan(UiController *ui,uint8_t raw,uint32_t now);
UiResult ui_controller_home(UiController *ui);
UiResult ui_controller_encoder(UiController *ui,int delta);
UiResult ui_controller_tick(UiController *ui,uint32_t now);
UiResult ui_controller_row(const UiController *ui,uint16_t index,UiRow *row);
#endif
