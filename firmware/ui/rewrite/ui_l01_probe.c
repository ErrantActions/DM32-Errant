/* SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 */
/* Isolated QEMU service test entry; never included by the production UI manifest. */
#include "ui_channel.h"
#include "ui_settings.h"

static UiChannel channel;
static uint32_t magic;

unsigned ui_l01_channel_probe(unsigned operation,unsigned argument,uint32_t number,const char *text)
{
    if(operation==0) {
        magic=0;
        UiChannelIo io;
        UiResult result=ui_l01_channel_io(&io);
        if(result!=UI_OK) return result;
        result=ui_channel_init(&channel,io);
        if(result==UI_OK) magic=0x4c303143;
        return result;
    }
    if(magic!=0x4c303143) return UI_BACKEND_FAILED;
    if(operation==1) return argument<=4000?ui_channel_open(&channel,(uint16_t)argument):UI_INVALID;
    if(operation==2) {
        if(argument>UI_CHANNEL_COLOR) return UI_INVALID;
        UiValue value;
        value.number=number;
        for(unsigned i=0;i<sizeof value.text;i++) value.text[i]=0;
        if(argument==UI_CHANNEL_NAME) {
            if(!text) return UI_INVALID;
            for(unsigned i=0;i<17 && text[i];i++) value.text[i]=text[i];
        }
        return ui_channel_stage(&channel,(UiChannelField)argument,&value);
    }
    if(operation==3) return ui_channel_commit(&channel);
    if(operation==4) return ui_channel_discard(&channel);
    if(operation==5) return (channel.opened?1u:0u)|(channel.dirty?2u:0u)|(channel.uncertain?4u:0u);
    if(operation==6) {
        if(argument>UI_CHANNEL_COLOR || argument==UI_CHANNEL_NAME ||
           number<0x18006000 || number>0x18006400 || (number&3u)) return UI_INVALID;
        UiValue value;
        UiResult result=ui_channel_value(&channel,(UiChannelField)argument,&value);
        if(result==UI_OK) *(uint32_t *)(uintptr_t)number=value.number;
        return result;
    }
    if(operation==7) {
        if(number<0x18006000 || number>0x18006400 || (number&3u)) return UI_INVALID;
        uint16_t current;
        UiResult result=ui_l01_channel_current(&current);
        if(result==UI_OK) *(uint32_t *)(uintptr_t)number=current;
        return result;
    }
    if(operation==8) return argument<=4000?ui_l01_channel_apply((uint16_t)argument):UI_INVALID;
    if(operation==9) {
        if(argument>UI_SETTING_TALK_PERMIT || number<0x18006000 || number>0x18006400 || (number&3u)) return UI_INVALID;
        uint8_t value;
        UiResult result=ui_l01_setting_value((UiSettingField)argument,&value);
        if(result==UI_OK) *(uint32_t *)(uintptr_t)number=value;
        return result;
    }
    if(operation==10) return argument<=UI_SETTING_TALK_PERMIT && number<=255?
        ui_l01_setting_apply((UiSettingField)argument,(uint8_t)number):UI_INVALID;
    return UI_INVALID;
}
