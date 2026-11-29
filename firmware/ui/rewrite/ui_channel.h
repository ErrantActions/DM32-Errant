/* SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 */
#ifndef ERRANT_UI_CHANNEL_H
#define ERRANT_UI_CHANNEL_H
#include "ui_core.h"

#define UI_CHANNEL_BYTES 48
typedef struct {
    void *context;
    UiResult (*read)(void *,uint16_t,uint8_t[UI_CHANNEL_BYTES]);
    UiResult (*write)(void *,uint16_t,const uint8_t[UI_CHANNEL_BYTES]);
} UiChannelIo;
typedef enum {
    UI_CHANNEL_RX, UI_CHANNEL_TX, UI_CHANNEL_POWER, UI_CHANNEL_NAME,
    UI_CHANNEL_BANDWIDTH, UI_CHANNEL_SLOT, UI_CHANNEL_COLOR
} UiChannelField;
typedef struct {
    UiChannelIo io;
    uint8_t original[UI_CHANNEL_BYTES], draft[UI_CHANNEL_BYTES];
    uint16_t channel;
    bool opened, dirty, uncertain;
} UiChannel;

UiResult ui_channel_init(UiChannel *channel,UiChannelIo io);
UiResult ui_channel_open(UiChannel *channel,uint16_t number);
UiResult ui_channel_value(const UiChannel *channel,UiChannelField field,UiValue *value);
/* Frequencies use stock 10 Hz units; RF band validation/apply is a separate service. */
UiResult ui_channel_stage(UiChannel *channel,UiChannelField field,const UiValue *value);
UiResult ui_channel_commit(void *context);
UiResult ui_channel_discard(void *context);
/* Exact L01 adapter: UI-task context only, never while holding the LCD/keypad lock. */
UiResult ui_l01_channel_io(UiChannelIo *io);
UiResult ui_l01_channel_current(uint16_t *channel);
/* Requires serialized selection ownership; does not change the selected channel. */
UiResult ui_l01_channel_apply(uint16_t channel);
#endif
