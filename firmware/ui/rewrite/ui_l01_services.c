/* SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 */
#include "ui_channel.h"
#include "ui_settings.h"
#if !defined(__csky__)
#error "The L01 absolute-address adapter must only be built for C-SKY."
#endif

#define PEND ((void (*)(void *,unsigned))0x0300c500)
#define POST ((void (*)(void *))0x0300c53c)
#define NVS_SEM ((void *)0x0003944c)
#define PAGE_COUNT (*(const volatile uint8_t *)0x030ab8cc)
#define PAGE_MAP ((const volatile uint8_t *)0x0002feb4)
#define ADDRESS ((void (*)(uint16_t,uint8_t *,uint16_t *))0x030542e8)
#define READ_PAGE ((void (*)(uint16_t,uint16_t,void *,uint16_t))0x0002b99c)
#define WRITE_BLOCK ((void (*)(uint8_t,uint16_t,const void *,uint16_t))0x0300f778)
#define ZONE_ADDRESS ((void (*)(uint8_t,uint8_t *,uint16_t *))0x030542ac)
#define LOAD_SYNC ((void (*)(uint16_t,uint8_t))0x03056b00)
#define SETTINGS ((const volatile uint8_t *)0x0003e9b0)
#define OPERATING_MODE (*(const volatile uint8_t *)0x0003e152)
#define TEMP_CHANNEL (*(const volatile uint16_t *)0x0003e19a)
#define SELECTED ((const volatile uint8_t *)0x0003e1d8)
#define CONFIG_GET ((uint8_t (*)(uint8_t))0x0304acdc)
#define CONFIG_SET ((uint8_t (*)(uint8_t,uint8_t))0x03049a4c)
#define VOICE_SET ((void (*)(uint8_t,uint8_t))0x0304b544)
#define BACKLIGHT_APPLY ((void (*)(uint8_t))0x0301b62c)

static bool profile(void)
{
    return *(const volatile uint32_t *)0x030542e8==0x740114c1 &&
           *(const volatile uint32_t *)0x0002b99c==0x6d4b14d2 &&
           *(const volatile uint32_t *)0x0300f778==0x152514d8 &&
           PAGE_COUNT>=1 && PAGE_COUNT<=200;
}
static UiResult address(uint16_t channel,uint8_t *block,uint16_t *offset)
{
    if(!profile()) return UI_BACKEND_FAILED;
    if(!channel || channel>4000) return UI_INVALID;
    uint16_t data_offset;
    ADDRESS(channel,block,&data_offset);
    if(*block<0x12 || *block>0x41 || data_offset<16 || data_offset+32u>0xfff) return UI_INVALID;
    *offset=(uint16_t)(data_offset-16);
    return UI_OK;
}
static uint16_t page(uint8_t block)
{
    uint16_t found=0;
    for(uint16_t i=1;i<=PAGE_COUNT;i++) if(PAGE_MAP[i]==block) {
        if(found) return 0;
        found=i;
    }
    return found;
}
static bool exists(uint16_t channel)
{
    uint16_t first=page(0x12);
    uint8_t count[2];
    if(!first) return false;
    READ_PAGE(first,0,count,2);
    uint16_t total=(uint16_t)(count[0]|((uint16_t)count[1]<<8));
    return total<=4000 && channel<=total;
}
static UiResult read_channel(void *context,uint16_t channel,uint8_t raw[UI_CHANNEL_BYTES])
{
    (void)context;
    uint8_t block;uint16_t offset;
    UiResult result=address(channel,&block,&offset);
    if(result!=UI_OK) return result;
    PEND(NVS_SEM,0);
    uint16_t physical=exists(channel)?page(block):0;
    if(physical) READ_PAGE(physical,offset,raw,UI_CHANNEL_BYTES);
    POST(NVS_SEM);
    return physical?UI_OK:UI_BACKEND_FAILED;
}
static UiResult write_channel(void *context,uint16_t channel,const uint8_t raw[UI_CHANNEL_BYTES])
{
    (void)context;
    uint8_t block;uint16_t offset;
    UiResult result=address(channel,&block,&offset);
    if(result!=UI_OK) return result;
    PEND(NVS_SEM,0);
    bool present=exists(channel) && page(block)!=0;
    POST(NVS_SEM);
    if(!present) return UI_BACKEND_FAILED;
    /* The stock writer owns its semaphore and copies the whole logical block.
       Its return is not a success status; ui_channel_commit requires readback. */
    WRITE_BLOCK(block,offset,raw,UI_CHANNEL_BYTES);
    return UI_OK;
}
UiResult ui_l01_channel_io(UiChannelIo *io)
{
    if(!io) return UI_INVALID;
    if(!profile()) return UI_BACKEND_FAILED;
    io->context=0;io->read=read_channel;io->write=write_channel;
    return UI_OK;
}
static bool radio_profile(void)
{
    return profile() && *(const volatile uint32_t *)0x030542ac==0x28007400 &&
           *(const volatile uint32_t *)0x03056b00==0x142214d3;
}
UiResult ui_l01_channel_current(uint16_t *channel)
{
    if(!channel) return UI_INVALID;
    if(!radio_profile()) return UI_BACKEND_FAILED;
    unsigned receiver=(SETTINGS[0x2d]>>7)&1u;
    if(!(SETTINGS[0x2d]&(1u<<receiver))) return UI_INVALID;
    uint16_t current;
    if(OPERATING_MODE>1) current=TEMP_CHANNEL;
    else {
        uint8_t block,zone=SETTINGS[receiver?0x13:0],position=SETTINGS[0x27+receiver];
        uint16_t offset;
        if(!zone || !position) return UI_BACKEND_FAILED;
        ZONE_ADDRESS(zone,&block,&offset);
        if(offset+145u>0xfff) return UI_BACKEND_FAILED;
        PEND(NVS_SEM,0);
        uint16_t physical=page(block);
        uint8_t count=0,member[2];
        if(physical) READ_PAGE(physical,(uint16_t)(offset+16),&count,1);
        if(!physical || count>64 || position>count) {POST(NVS_SEM);return UI_BACKEND_FAILED;}
        READ_PAGE(physical,(uint16_t)(offset+17+2u*(position-1)),member,2);
        POST(NVS_SEM);
        current=(uint16_t)(member[0]|((uint16_t)member[1]<<8));
    }
    if(!current || current>4000) return UI_INVALID;
    *channel=current;
    return UI_OK;
}
UiResult ui_l01_channel_apply(uint16_t number)
{
    uint16_t current;
    UiResult result=ui_l01_channel_current(&current);
    if(result!=UI_OK) return result;
    if(current!=number) return UI_CONFLICT;
    UiChannelIo io;
    result=ui_l01_channel_io(&io);
    if(result!=UI_OK) return result;
    UiChannel expected;
    result=ui_channel_init(&expected,io);
    if(result!=UI_OK) return result;
    result=ui_channel_open(&expected,number);
    if(result!=UI_OK) return result;
    UiValue rx;
    result=ui_channel_value(&expected,UI_CHANNEL_RX,&rx);
    if(result!=UI_OK) return result;
    LOAD_SYNC(number,1);
    uint32_t actual_rx=SELECTED[0]|((uint32_t)SELECTED[1]<<8)|((uint32_t)SELECTED[2]<<16)|((uint32_t)SELECTED[3]<<24);
    if(actual_rx!=rx.number || (SELECTED[8]&6u)!=(expected.draft[0x18]&6u) ||
       (SELECTED[9]&128u)!=(expected.draft[0x19]&128u)) return UI_BACKEND_FAILED;
    if((expected.draft[0x18]&16u) && (SELECTED[13]&31u)!=(expected.draft[0x1d]&31u)) return UI_BACKEND_FAILED;
    for(unsigned i=0;i<16;i++) if(SELECTED[32+i]!=expected.draft[i]) return UI_BACKEND_FAILED;
    return UI_OK;
}
static bool setting_profile(void)
{
    return profile() && *(const volatile uint32_t *)0x0304acdc==0x38447400 &&
           *(const volatile uint32_t *)0x03049a4c==0x142314d2 &&
           *(const volatile uint32_t *)0x0304b544==0x142114d3 &&
           *(const volatile uint32_t *)0x0301b62c==0x748014d0;
}
static UiResult setting_info(UiSettingField field,uint8_t *parameter,uint8_t *count,uint16_t *offset)
{
    switch(field) {
    case UI_SETTING_BACKLIGHT:*parameter=49;*count=6;*offset=0x30;return UI_OK;
    case UI_SETTING_LIGHT_TIME:*parameter=45;*count=12;*offset=0x31;return UI_OK;
    case UI_SETTING_KEY_TONE:*parameter=17;*count=2;*offset=0x20;return UI_OK;
    case UI_SETTING_SMS_PROMPT:*parameter=18;*count=2;*offset=0x20;return UI_OK;
    case UI_SETTING_GROUP_CALL:*parameter=19;*count=2;*offset=0x20;return UI_OK;
    case UI_SETTING_PRIVATE_CALL:*parameter=20;*count=2;*offset=0x20;return UI_OK;
    case UI_SETTING_CALL_END:*parameter=21;*count=2;*offset=0x20;return UI_OK;
    case UI_SETTING_TALK_PERMIT:*parameter=22;*count=2;*offset=0x20;return UI_OK;
    default:return UI_INVALID;
    }
}
UiResult ui_l01_setting_value(UiSettingField field,uint8_t *value)
{
    if(!value) return UI_INVALID;
    if(!setting_profile()) return UI_BACKEND_FAILED;
    uint8_t parameter,count;uint16_t offset;
    UiResult result=setting_info(field,&parameter,&count,&offset);
    if(result!=UI_OK) return result;
    uint8_t current=CONFIG_GET(parameter);
    if(current>=count) return UI_INVALID;
    *value=current;
    return UI_OK;
}
UiResult ui_l01_setting_apply(UiSettingField field,uint8_t value)
{
    if(!setting_profile()) return UI_BACKEND_FAILED;
    uint8_t parameter,count;uint16_t offset;
    UiResult result=setting_info(field,&parameter,&count,&offset);
    if(result!=UI_OK) return result;
    if(value>=count) return UI_INVALID;
    if(field>=UI_SETTING_KEY_TONE) VOICE_SET((uint8_t)(field-UI_SETTING_KEY_TONE),(uint8_t)(value^1u));
    else if(CONFIG_SET(parameter,value)!=1) return UI_BACKEND_FAILED;
    uint8_t persisted=0;
    PEND(NVS_SEM,0);
    uint16_t physical=page(4);
    if(physical) READ_PAGE(physical,offset,&persisted,1);
    POST(NVS_SEM);
    if(!physical) return UI_COMMIT_UNCERTAIN;
    if(field>=UI_SETTING_KEY_TONE) persisted=(persisted>>(8u-(unsigned)field))&1u;
    uint8_t current;
    result=ui_l01_setting_value(field,&current);
    if(result!=UI_OK || current!=value || persisted!=value) return UI_COMMIT_UNCERTAIN;
    if(field==UI_SETTING_BACKLIGHT) BACKLIGHT_APPLY(value);
    return UI_OK;
}
