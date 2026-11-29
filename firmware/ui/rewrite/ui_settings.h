/* SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 */
#ifndef ERRANT_UI_SETTINGS_H
#define ERRANT_UI_SETTINGS_H
#include "ui_core.h"

typedef enum {
    UI_SETTING_BACKLIGHT, UI_SETTING_LIGHT_TIME, UI_SETTING_KEY_TONE,
    UI_SETTING_SMS_PROMPT, UI_SETTING_GROUP_CALL, UI_SETTING_PRIVATE_CALL,
    UI_SETTING_CALL_END, UI_SETTING_TALK_PERMIT
} UiSettingField;
UiResult ui_l01_setting_value(UiSettingField field,uint8_t *value);
/* A commit endpoint, not a draft-staging callback. */
UiResult ui_l01_setting_apply(UiSettingField field,uint8_t value);
#endif
