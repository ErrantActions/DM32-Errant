/* SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 */
#ifndef ERRANT_UI_ROUTES_H
#define ERRANT_UI_ROUTES_H
#include "ui_core.h"

enum { UI_ROUTE_FM=1, UI_ROUTE_DMR=2 };
#define UI_ROUTE_COUNT 168
typedef struct {
    uint16_t id;
    const char *group, *label;
    uint8_t modes;
} UiRoute;
typedef UiResult (*UiActivate)(void *context,uint16_t route,uint16_t entity);
typedef struct {
    uint16_t route;
    UiActivate activate;
} UiBinding;

extern const UiRoute ui_routes[UI_ROUTE_COUNT];
UiResult ui_bindings_validate(const UiBinding *bindings,size_t count);
#endif
