/* SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 */
#include "ui_input.h"
#include <string.h>

void ui_input_begin(UiInput *input)
{
    memset(input,0,sizeof *input);
}

static UiResult decode(uint8_t raw,UiInputEvent *event)
{
    event->kind=UI_INPUT_KEY;
    switch(raw) {
    case 2:event->key=UI_UP;break;
    case 5:event->key=UI_DOWN;break;
    case 3:event->key=UI_OK_KEY;break;
    case 6:event->key=UI_BACK_KEY;break;
    case 9:event->key=UI_LEFT;break;
    case 12:event->key=UI_RIGHT;break;
    case 13:event->key=UI_STAR;break;
    case 14:event->key=UI_HASH;break;
    case 15:event->key=UI_DIGIT_0;break;
    case 7:event->kind=UI_INPUT_AUX1;break;
    case 4:event->kind=UI_INPUT_AUX2;break;
    default:
        if(raw<16 || raw>24) {event->kind=UI_INPUT_NONE;return UI_INVALID;}
        event->key=(UiKey)(UI_DIGIT_1+raw-16);
    }
    return UI_OK;
}

UiResult ui_input_scan(UiInput *input,uint8_t raw,uint32_t now,UiInputEvent *event)
{
    if(!input || !event) return UI_INVALID;
    *event=input->queued;
    input->queued=(UiInputEvent){.kind=UI_INPUT_NONE};
    if(raw==0x65) raw=0;
    UiInputEvent decoded={0};
    if(raw && decode(raw,&decoded)!=UI_OK) return UI_INVALID;
    if(raw!=input->candidate) {input->candidate=raw;input->samples=1;}
    else if(input->samples<2) input->samples++;
    if(input->samples==2 && raw!=input->confirmed) {
        uint8_t previous=input->confirmed;
        input->confirmed=raw;
        if(previous==6 && !input->home_sent) *event=(UiInputEvent){UI_INPUT_KEY,UI_BACK_KEY};
        if(raw==6) {input->back_at=now;input->home_sent=false;}
        else if(raw) {
            if(event->kind!=UI_INPUT_NONE) input->queued=decoded;
            else *event=decoded;
        }
    }
    if(input->confirmed==6 && raw==6 && !input->home_sent && (uint32_t)(now-input->back_at)>=600) {
        input->home_sent=true;
        *event=(UiInputEvent){.kind=UI_INPUT_HOME};
    }
    return UI_OK;
}
