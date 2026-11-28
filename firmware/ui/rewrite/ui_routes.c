/* SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 */
#include "ui_routes.h"

const UiRoute ui_routes[UI_ROUTE_COUNT]={
#include "ui_routes.inc"
};

UiResult ui_bindings_validate(const UiBinding *bindings,size_t count)
{
    if(!bindings || count!=UI_ROUTE_COUNT) return UI_BACKEND_FAILED;
    for(size_t i=0;i<count;i++) {
        if(bindings[i].route!=ui_routes[i].id || !bindings[i].activate) return UI_BACKEND_FAILED;
    }
    return UI_OK;
}
