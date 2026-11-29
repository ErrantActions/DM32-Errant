/* SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 */
#include "ui_channel.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint8_t stored[UI_CHANNEL_BYTES]={
    'T','E','S','T',' ','F','M',0,0,0,0,0,0,0,0,0,
    0,0,0x55,0x14,0,0,0x55,0x14,0xa2,0xbd,0x67,0x89,0xab,0xab,0xef,0x01,
    0x34,0xff,0xff,0xff,0xff,0x56,0x78,0x9a,0xbc,0xde,0xf0,0x12,0x34,0x56,0x78,0x9a
};
static unsigned writes;
static bool fail_after_write, apply_write=true;
static unsigned failure_after;
static UiResult read_result=UI_OK;
static UiResult read_record(void *context,uint16_t channel,uint8_t *raw)
{
    (void)context;assert(channel==1);
    if(read_result!=UI_OK) return read_result;
    if(fail_after_write && writes>failure_after) return UI_BACKEND_FAILED;
    memcpy(raw,stored,UI_CHANNEL_BYTES);return UI_OK;
}
static UiResult write_record(void *context,uint16_t channel,const uint8_t *raw)
{
    (void)context;assert(channel==1);writes++;
    if(apply_write) memcpy(stored,raw,UI_CHANNEL_BYTES);
    return UI_OK;
}
int main(void)
{
    UiChannel channel;
    UiChannelIo io={.read=read_record,.write=write_record};
    assert(ui_channel_init(&channel,io)==UI_OK);
    assert(ui_channel_open(&channel,1)==UI_OK);
    uint8_t original[UI_CHANNEL_BYTES];memcpy(original,stored,sizeof original);
    UiValue value={.number=14552500},got;
    assert(ui_channel_stage(&channel,UI_CHANNEL_RX,&value)==UI_OK);
    value.number=43352500;
    assert(ui_channel_stage(&channel,UI_CHANNEL_TX,&value)==UI_OK);
    value.number=2;
    assert(ui_channel_stage(&channel,UI_CHANNEL_POWER,&value)==UI_OK);
    value.number=0;
    assert(ui_channel_stage(&channel,UI_CHANNEL_BANDWIDTH,&value)==UI_OK);
    strcpy(value.text,"ABCDEFGHIJKLMNOP");
    assert(ui_channel_stage(&channel,UI_CHANNEL_NAME,&value)==UI_OK);
    assert(ui_channel_value(&channel,UI_CHANNEL_RX,&got)==UI_OK && got.number==14552500);
    assert(ui_channel_value(&channel,UI_CHANNEL_NAME,&got)==UI_OK && strcmp(got.text,value.text)==0);
    assert(memcmp(stored,original,sizeof stored)==0 && writes==0);
    assert(ui_channel_open(&channel,2)==UI_NEEDS_CONFIRMATION);
    assert(ui_channel_commit(&channel)==UI_OK && !channel.dirty && writes==1);
    assert(memcmp(stored+0x10,"\0\x25\x55\x14",4)==0);
    assert(memcmp(stored+0x14,"\0\x25\x35\x43",4)==0);
    assert(stored[0x18]==0xa4 && stored[0x19]==0x3d);
    assert(memcmp(stored+0x1a,original+0x1a,UI_CHANNEL_BYTES-0x1a)==0);
    value.number=0;
    assert(ui_channel_stage(&channel,UI_CHANNEL_POWER,&value)==UI_OK);
    fail_after_write=true;failure_after=writes;
    assert(ui_channel_commit(&channel)==UI_COMMIT_UNCERTAIN && channel.uncertain && channel.dirty);
    assert(ui_channel_discard(&channel)==UI_COMMIT_UNCERTAIN);
    assert(ui_channel_stage(&channel,UI_CHANNEL_POWER,&value)==UI_OK);
    value.number=1;
    assert(ui_channel_stage(&channel,UI_CHANNEL_POWER,&value)==UI_COMMIT_UNCERTAIN);
    fail_after_write=false;
    assert(ui_channel_commit(&channel)==UI_OK && writes==2 && !channel.uncertain);
    value.number=2;
    assert(ui_channel_stage(&channel,UI_CHANNEL_POWER,&value)==UI_OK);
    stored[0]='E';
    assert(ui_channel_commit(&channel)==UI_CONFLICT && writes==2 && channel.dirty);
    assert(ui_channel_discard(&channel)==UI_OK && stored[0]=='E');
    assert(ui_channel_open(&channel,1)==UI_OK);
    apply_write=false;
    assert(ui_channel_stage(&channel,UI_CHANNEL_POWER,&value)==UI_OK);
    assert(ui_channel_commit(&channel)==UI_BACKEND_FAILED && channel.dirty && !channel.uncertain);
    assert(ui_channel_discard(&channel)==UI_OK);
    apply_write=true;stored[0x18]|=0x10;
    assert(ui_channel_open(&channel,1)==UI_OK);
    value.number=3;
    assert(ui_channel_stage(&channel,UI_CHANNEL_COLOR,&value)==UI_OK);
    value.number=1;
    assert(ui_channel_stage(&channel,UI_CHANNEL_SLOT,&value)==UI_OK);
    assert(channel.draft[0x1d]==0xb3);
    assert(ui_channel_stage(&channel,UI_CHANNEL_BANDWIDTH,&value)==UI_INVALID);
    value.number=16;
    assert(ui_channel_stage(&channel,UI_CHANNEL_COLOR,&value)==UI_INVALID);
    assert(channel.draft[0x1d]==0xb3);
    assert(ui_channel_discard(&channel)==UI_OK);
    read_result=UI_CHANGED;
    assert(ui_channel_open(&channel,1)==UI_BACKEND_FAILED);
    puts("PASS: native channel BCD/name/bit preservation, staged edits, verified save, conflict and uncertain-commit protection");
    return 0;
}
