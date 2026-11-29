/* SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 */
#include "ui_channel.h"

static void copy(uint8_t *out,const uint8_t *in)
{
    for(unsigned i=0;i<UI_CHANNEL_BYTES;i++) out[i]=in[i];
}
static bool equal(const uint8_t *a,const uint8_t *b)
{
    for(unsigned i=0;i<UI_CHANNEL_BYTES;i++) if(a[i]!=b[i]) return false;
    return true;
}
static UiResult failure(UiResult result)
{
    return result>=UI_INVALID && result!=UI_PENDING?result:UI_BACKEND_FAILED;
}
static UiResult frequency(const uint8_t *raw,uint32_t *value)
{
    uint32_t number=0;
    for(int nibble=7;nibble>=0;nibble--) {
        unsigned digit=(raw[nibble/2]>>(4*(nibble%2)))&15u;
        if(digit>9) return UI_INVALID;
        number=number*10+digit;
    }
    if(!number) return UI_INVALID;
    *value=number;
    return UI_OK;
}
static unsigned name_length(const uint8_t *raw)
{
    unsigned length=0;
    while(length<16 && raw[length] && raw[length]!=0xff) {
        if(raw[length]<32 || raw[length]>126) return 0;
        length++;
    }
    return length;
}

UiResult ui_channel_init(UiChannel *channel,UiChannelIo io)
{
    if(!channel) return UI_INVALID;
    channel->opened=false;channel->dirty=false;channel->uncertain=false;
    channel->io.context=io.context;channel->io.read=io.read;channel->io.write=io.write;
    if(!io.read || !io.write) return UI_BACKEND_FAILED;
    return UI_OK;
}
UiResult ui_channel_open(UiChannel *channel,uint16_t number)
{
    if(!channel || !channel->io.read || !channel->io.write || !number || number>4000) return UI_INVALID;
    if(channel->dirty || channel->uncertain) return UI_NEEDS_CONFIRMATION;
    uint8_t raw[UI_CHANNEL_BYTES];
    UiResult result=channel->io.read(channel->io.context,number,raw);
    if(result!=UI_OK) return failure(result);
    uint32_t rx,tx;
    if(!name_length(raw) || frequency(raw+0x10,&rx)!=UI_OK || frequency(raw+0x14,&tx)!=UI_OK ||
       ((raw[0x18]>>1)&3u)>2) return UI_INVALID;
    copy(channel->original,raw);copy(channel->draft,raw);
    channel->channel=number;channel->opened=true;channel->dirty=false;channel->uncertain=false;
    return UI_OK;
}
UiResult ui_channel_value(const UiChannel *channel,UiChannelField field,UiValue *value)
{
    if(!channel || !channel->opened || !value) return UI_INVALID;
    const uint8_t *raw=channel->draft;
    for(unsigned i=0;i<sizeof *value;i++) ((uint8_t *)value)[i]=0;
    switch(field) {
    case UI_CHANNEL_RX:return frequency(raw+0x10,&value->number);
    case UI_CHANNEL_TX:return frequency(raw+0x14,&value->number);
    case UI_CHANNEL_POWER:
        value->number=(raw[0x18]>>1)&3u;
        return value->number<=2?UI_OK:UI_INVALID;
    case UI_CHANNEL_NAME: {
        unsigned length=name_length(raw);
        if(!length) return UI_INVALID;
        for(unsigned i=0;i<length;i++) value->text[i]=(char)raw[i];
        return UI_OK;
    }
    case UI_CHANNEL_BANDWIDTH:
        if(raw[0x18]&16u) return UI_INVALID;
        value->number=(raw[0x19]>>7)&1u;return UI_OK;
    case UI_CHANNEL_SLOT:
        if(!(raw[0x18]&16u)) return UI_INVALID;
        value->number=(raw[0x1d]>>4)&1u;return UI_OK;
    case UI_CHANNEL_COLOR:
        if(!(raw[0x18]&16u)) return UI_INVALID;
        value->number=raw[0x1d]&15u;return UI_OK;
    default:return UI_INVALID;
    }
}
UiResult ui_channel_stage(UiChannel *channel,UiChannelField field,const UiValue *value)
{
    if(!channel || !channel->opened || !value) return UI_INVALID;
    if(channel->uncertain) {
        UiValue current;
        UiResult result=ui_channel_value(channel,field,&current);
        if(result!=UI_OK) return result;
        if(field==UI_CHANNEL_NAME) {
            for(unsigned i=0;i<=16;i++) if(current.text[i]!=value->text[i]) return UI_COMMIT_UNCERTAIN;
        } else if(current.number!=value->number) return UI_COMMIT_UNCERTAIN;
        return UI_OK;
    }
    uint8_t *raw=channel->draft;
    switch(field) {
    case UI_CHANNEL_RX:
    case UI_CHANNEL_TX: {
        if(!value->number || value->number>99999999u) return UI_INVALID;
        uint32_t number=value->number;
        unsigned offset=field==UI_CHANNEL_RX?0x10:0x14;
        for(unsigned i=0;i<4;i++) {
            unsigned low=number%10;number/=10;
            raw[offset+i]=(uint8_t)(low|((number%10)<<4));number/=10;
        }
        break;
    }
    case UI_CHANNEL_POWER:
        if(value->number>2) return UI_INVALID;
        raw[0x18]=(uint8_t)((raw[0x18]&~6u)|(value->number<<1));break;
    case UI_CHANNEL_NAME: {
        unsigned length=0;
        while(length<=16 && value->text[length]) {
            unsigned char c=(unsigned char)value->text[length];
            if(c<32 || c>126) return UI_INVALID;
            length++;
        }
        if(!length || length>16) return UI_INVALID;
        for(unsigned i=0;i<16;i++) raw[i]=i<length?(uint8_t)value->text[i]:0;
        break;
    }
    case UI_CHANNEL_BANDWIDTH:
        if(value->number>1 || (raw[0x18]&16u)) return UI_INVALID;
        raw[0x19]=(uint8_t)((raw[0x19]&0x7fu)|(value->number<<7));break;
    case UI_CHANNEL_SLOT:
        if(value->number>1 || !(raw[0x18]&16u)) return UI_INVALID;
        raw[0x1d]=(uint8_t)((raw[0x1d]&~16u)|(value->number<<4));break;
    case UI_CHANNEL_COLOR:
        if(value->number>15 || !(raw[0x18]&16u)) return UI_INVALID;
        raw[0x1d]=(uint8_t)((raw[0x1d]&0xf0u)|value->number);break;
    default:return UI_INVALID;
    }
    channel->dirty=!equal(raw,channel->original);
    return UI_OK;
}
static UiResult saved(UiChannel *channel)
{
    copy(channel->original,channel->draft);
    channel->dirty=false;channel->uncertain=false;
    return UI_OK;
}
UiResult ui_channel_commit(void *context)
{
    UiChannel *channel=context;
    if(!channel || !channel->opened) return UI_INVALID;
    if(!channel->dirty && !channel->uncertain) return UI_OK;
    uint8_t current[UI_CHANNEL_BYTES];
    UiResult result=channel->io.read(channel->io.context,channel->channel,current);
    if(result!=UI_OK) return failure(result);
    if(equal(current,channel->draft)) return saved(channel);
    if(!equal(current,channel->original)) return channel->uncertain?UI_COMMIT_UNCERTAIN:UI_CONFLICT;
    channel->uncertain=true;
    result=channel->io.write(channel->io.context,channel->channel,channel->draft);
    if(result!=UI_OK) return UI_COMMIT_UNCERTAIN;
    result=channel->io.read(channel->io.context,channel->channel,current);
    if(result!=UI_OK) return UI_COMMIT_UNCERTAIN;
    if(equal(current,channel->draft)) return saved(channel);
    if(equal(current,channel->original)) {
        channel->uncertain=false;
        return UI_BACKEND_FAILED;
    }
    return UI_COMMIT_UNCERTAIN;
}
UiResult ui_channel_discard(void *context)
{
    UiChannel *channel=context;
    if(!channel || !channel->opened) return UI_INVALID;
    if(channel->uncertain) return UI_COMMIT_UNCERTAIN;
    copy(channel->draft,channel->original);channel->dirty=false;channel->opened=false;
    return UI_OK;
}
