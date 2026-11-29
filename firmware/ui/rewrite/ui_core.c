/* SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 */
#include "ui_core.h"
#include <string.h>

static const char *const alphabet[]={
    " ",".,?!-1","abc2","def3","ghi4","jkl5","mno6","pqrs7","tuv8","wxyz9"
};

static void decimal(char *out,uint32_t value,unsigned digits)
{
    for(unsigned i=digits;i;i--) {out[i-1]=(char)('0'+value%10);value/=10;}
    out[digits]=0;
}

static unsigned number_length(uint32_t value)
{
    unsigned length=1;
    while(value>=10) {value/=10;length++;}
    return length;
}

static UiResult scale_for(unsigned decimals,uint32_t *scale)
{
    if(decimals>9) return UI_INVALID;
    *scale=1;
    for(unsigned i=0;i<decimals;i++) *scale*=10;
    return UI_OK;
}

UiResult ui_editor_begin(UiEditor *e,const UiField *field,const UiValue *value)
{
    if(!e || !field || !value || field->kind>UI_CHOICE) return UI_INVALID;
    if(field->minimum>field->maximum || field->text_maximum>UI_TEXT_MAX ||
       field->text_minimum>field->text_maximum) return UI_INVALID;
    if(field->kind==UI_UNSIGNED && field->decimals) return UI_INVALID;
    if(field->kind==UI_CHOICE && (!field->choices || value->number>=field->choices)) return UI_INVALID;
    if((field->kind==UI_UNSIGNED || field->kind==UI_FIXED) &&
       (value->number<field->minimum || value->number>field->maximum)) return UI_INVALID;
    uint32_t scale;
    if(scale_for(field->decimals,&scale)!=UI_OK) return UI_INVALID;
    if(field->kind==UI_TEXT) {
        size_t length=0;
        while(length<=UI_TEXT_MAX && value->text[length]) {
            unsigned char c=(unsigned char)value->text[length];
            if(c<32 || c>126) return UI_INVALID;
            length++;
        }
        if(length<field->text_minimum || length>field->text_maximum) return UI_INVALID;
    }
    memset(e,0,sizeof *e);
    e->field=*field;e->original=*value;
    if(field->kind==UI_CHOICE) e->choice=(uint16_t)value->number;
    else if(field->kind==UI_TEXT) {
        memcpy(e->text,value->text,strlen(value->text)+1);
        e->length=(uint16_t)strlen(e->text);
    } else {
        uint32_t whole=value->number/scale;
        unsigned digits=number_length(whole);
        decimal(e->text,whole,digits);
        if(field->kind==UI_FIXED && field->decimals) {
            e->text[digits]='.';
            decimal(e->text+digits+1,value->number%scale,field->decimals);
        }
        e->length=(uint16_t)strlen(e->text);
        e->input_mode=2;
    }
    e->cursor=e->length;
    return UI_OK;
}

void ui_editor_tick(UiEditor *e,uint32_t now)
{
    if(e->tap_pending && (uint32_t)(now-e->tap_at)>=800) e->tap_pending=false;
}

static UiResult insert(UiEditor *e,char c)
{
    unsigned limit=e->field.kind==UI_TEXT?e->field.text_maximum:UI_TEXT_MAX;
    if(e->length>=limit) return UI_FULL;
    memmove(e->text+e->cursor+1,e->text+e->cursor,e->length-e->cursor+1);
    e->text[e->cursor++]=c;e->length++;
    return UI_CHANGED;
}

UiResult ui_editor_value(const UiEditor *e,UiValue *out)
{
    if(!e || !out) return UI_INVALID;
    UiValue candidate={0};
    if(e->field.kind==UI_CHOICE) {
        if(e->choice>=e->field.choices) return UI_INVALID;
        candidate.number=e->choice;
    } else if(e->field.kind==UI_TEXT) {
        if(e->length<e->field.text_minimum || e->length>e->field.text_maximum) return UI_INVALID;
        memcpy(candidate.text,e->text,e->length+1);
    } else {
        if(!e->length) return UI_INVALID;
        uint32_t number=0;
        unsigned fraction=0;
        bool point=false,digit=false;
        for(unsigned i=0;i<e->length;i++) {
            char c=e->text[i];
            if(c=='.' && e->field.kind==UI_FIXED && !point) {point=true;continue;}
            if(c<'0' || c>'9') return UI_INVALID;
            if(point && ++fraction>e->field.decimals) return UI_INVALID;
            unsigned next=(unsigned)(c-'0');
            if(number>(UINT32_MAX-next)/10) return UI_INVALID;
            number=number*10+next;digit=true;
        }
        if(!digit || (point && !fraction)) return UI_INVALID;
        if(e->field.kind==UI_FIXED) {
            while(fraction++<e->field.decimals) {
                if(number>UINT32_MAX/10) return UI_INVALID;
                number*=10;
            }
        }
        if(number<e->field.minimum || number>e->field.maximum) return UI_INVALID;
        candidate.number=number;
    }
    *out=candidate;
    return UI_OK;
}

UiResult ui_editor_key(UiEditor *e,UiKey key,uint32_t now)
{
    if(!e) return UI_INVALID;
    ui_editor_tick(e,now);
    if(key==UI_BACK_KEY) return UI_CANCELLED;
    if(key==UI_OK_KEY) {
        UiValue value;
        return ui_editor_value(e,&value)==UI_OK?UI_ACCEPTED:UI_INVALID;
    }
    if(e->field.kind==UI_CHOICE) {
        if(key!=UI_UP && key!=UI_DOWN && key!=UI_LEFT && key!=UI_RIGHT) return UI_INVALID;
        int delta=(key==UI_UP || key==UI_LEFT)?-1:1;
        e->choice=(uint16_t)((e->choice+e->field.choices+delta)%e->field.choices);
        return UI_CHANGED;
    }
    if(key==UI_LEFT || key==UI_RIGHT) {
        e->tap_pending=false;
        if(key==UI_LEFT && e->cursor) e->cursor--;
        if(key==UI_RIGHT && e->cursor<e->length) e->cursor++;
        return UI_CHANGED;
    }
    if(key==UI_STAR) {
        e->tap_pending=false;
        if(!e->cursor) return UI_OK;
        memmove(e->text+e->cursor-1,e->text+e->cursor,e->length-e->cursor+1);
        e->cursor--;e->length--;
        return UI_CHANGED;
    }
    if(key==UI_HASH) {
        e->tap_pending=false;
        if(e->field.kind==UI_TEXT) {e->input_mode=(uint8_t)((e->input_mode+1)%3);return UI_CHANGED;}
        if(e->field.kind!=UI_FIXED || strchr(e->text,'.')) return UI_INVALID;
        return insert(e,'.');
    }
    if(key<UI_DIGIT_0 || key>UI_DIGIT_9) return UI_INVALID;
    unsigned digit=(unsigned)(key-UI_DIGIT_0);
    if(e->input_mode==2) {
        e->tap_pending=false;
        return insert(e,(char)('0'+digit));
    }
    const char *letters=alphabet[digit];
    unsigned index=0;
    if(digit && e->tap_pending && e->tap_digit==digit) {
        index=(e->tap_index+1)%(unsigned)strlen(letters);
        e->tap_index=(uint8_t)index;e->tap_at=now;
        char c=letters[index];
        if(e->input_mode==1 && c>='a' && c<='z') c=(char)(c-'a'+'A');
        e->text[e->cursor-1]=c;
        return UI_CHANGED;
    }
    e->tap_pending=false;
    char c=letters[0];
    if(e->input_mode==1 && c>='a' && c<='z') c=(char)(c-'a'+'A');
    UiResult result=insert(e,c);
    if(result==UI_CHANGED && digit) {
        e->tap_pending=true;e->tap_digit=(uint8_t)digit;e->tap_index=0;e->tap_at=now;
    }
    return result;
}

void ui_navigation_begin(UiNavigation *nav,uint16_t home,UiTransaction transaction)
{
    memset(nav,0,sizeof *nav);
    nav->frames[0].screen=home;nav->depth=1;nav->transaction=transaction;
}

const UiFrame *ui_navigation_frame(const UiNavigation *nav)
{
    return &nav->frames[nav->depth-1];
}

UiResult ui_navigation_push(UiNavigation *nav,uint16_t screen,uint16_t entity)
{
    if(nav->confirmation) return UI_NEEDS_CONFIRMATION;
    if(nav->depth>=UI_STACK_MAX) return UI_STACK_FULL;
    nav->frames[nav->depth++]=(UiFrame){.screen=screen,.entity=entity};
    return UI_CHANGED;
}

UiResult ui_navigation_focus(UiNavigation *nav,int delta,uint16_t count)
{
    if(nav->confirmation) return UI_NEEDS_CONFIRMATION;
    if(!count) return UI_INVALID;
    UiFrame *frame=&nav->frames[nav->depth-1];
    int64_t next=(int64_t)frame->focus+delta;
    next%=count;
    if(next<0) next+=count;
    frame->focus=(uint16_t)next;
    return UI_CHANGED;
}

static UiResult leave(UiNavigation *nav,bool home)
{
    if(home) nav->depth=1;
    else if(nav->depth>1) nav->depth--;
    return UI_CHANGED;
}

UiResult ui_navigation_leave(UiNavigation *nav,bool home)
{
    if(nav->dirty) {
        nav->confirmation=true;nav->leaving_home=home;
        return UI_NEEDS_CONFIRMATION;
    }
    return leave(nav,home);
}

UiResult ui_navigation_resolve(UiNavigation *nav,UiLeaveChoice choice)
{
    if(!nav->confirmation) return UI_INVALID;
    if(choice>UI_DISCARD_CHANGES) return UI_INVALID;
    if(choice==UI_KEEP_EDITING) {nav->confirmation=false;return UI_CHANGED;}
    UiResult (*operation)(void *)=choice==UI_SAVE_CHANGES?nav->transaction.commit:
                                 choice==UI_DISCARD_CHANGES?nav->transaction.discard:NULL;
    if(!operation) return UI_BACKEND_FAILED;
    UiResult result=operation(nav->transaction.context);
    if(result!=UI_OK) return result>=UI_INVALID?result:UI_BACKEND_FAILED;
    nav->dirty=false;nav->confirmation=false;
    return leave(nav,nav->leaving_home);
}
