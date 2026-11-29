/* SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 */
#include "ui_core.h"
#include "ui_routes.h"
#include "ui_input.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void clear(UiEditor *e)
{
    while(e->cursor) assert(ui_editor_key(e,UI_STAR,0)==UI_CHANGED);
}
static void type(UiEditor *e,const char *s)
{
    for(;*s;s++) {
        UiKey key=*s=='.'?UI_HASH:(UiKey)(UI_DIGIT_0+*s-'0');
        assert(ui_editor_key(e,key,0)==UI_CHANGED);
    }
}
static UiResult save_result=UI_OK;
static unsigned saves,discards;
static UiResult save(void *context) {assert(context==&saves);saves++;return save_result;}
static UiResult discard(void *context) {(void)context;discards++;return UI_OK;}
static UiResult activate(void *context,uint16_t route,uint16_t entity)
{
    (void)context;(void)route;(void)entity;return UI_OK;
}

int main(void)
{
    UiEditor editor;
    UiField name={.kind=UI_TEXT,.text_minimum=1,.text_maximum=16};
    UiValue value={.text="TEST"};
    assert(ui_editor_begin(&editor,&name,&value)==UI_OK);
    clear(&editor);
    assert(ui_editor_key(&editor,UI_DIGIT_2,100)==UI_CHANGED);
    assert(ui_editor_key(&editor,UI_DIGIT_2,200)==UI_CHANGED);
    assert(strcmp(editor.text,"b")==0);
    assert(ui_editor_key(&editor,UI_DIGIT_2,1000)==UI_CHANGED);
    assert(strcmp(editor.text,"ba")==0);
    assert(ui_editor_key(&editor,UI_LEFT,1010)==UI_CHANGED);
    assert(ui_editor_key(&editor,UI_DIGIT_3,1020)==UI_CHANGED);
    assert(strcmp(editor.text,"bda")==0);
    assert(ui_editor_key(&editor,UI_STAR,1030)==UI_CHANGED);
    assert(strcmp(editor.text,"ba")==0);
    assert(ui_editor_key(&editor,UI_HASH,1040)==UI_CHANGED);
    assert(ui_editor_key(&editor,UI_DIGIT_3,1050)==UI_CHANGED);
    assert(strcmp(editor.text,"bDa")==0);
    assert(ui_editor_key(&editor,UI_BACK_KEY,1100)==UI_CANCELLED);
    assert(strcmp(editor.original.text,"TEST")==0);
    puts("PASS: native multi-tap, timeout, cursor, case, delete and field cancel");

    UiField frequency={.kind=UI_FIXED,.minimum=13600000,.maximum=17400000,.decimals=5};
    value=(UiValue){.number=14550000};
    assert(ui_editor_begin(&editor,&frequency,&value)==UI_OK);
    assert(strcmp(editor.text,"145.50000")==0);
    clear(&editor);type(&editor,"146.52");
    assert(ui_editor_value(&editor,&value)==UI_OK && value.number==14652000);
    clear(&editor);type(&editor,"175");
    value.number=123;
    assert(ui_editor_value(&editor,&value)==UI_INVALID && value.number==123);
    clear(&editor);type(&editor,"146.123456");
    assert(ui_editor_key(&editor,UI_OK_KEY,0)==UI_INVALID);
    clear(&editor);type(&editor,"999999999999999999999");
    assert(ui_editor_value(&editor,&value)==UI_INVALID);
    puts("PASS: native fixed-point frequency editing, precision, bounds and overflow");

    UiField choice={.kind=UI_CHOICE,.choices=3};
    value=(UiValue){.number=1};
    assert(ui_editor_begin(&editor,&choice,&value)==UI_OK);
    assert(ui_editor_key(&editor,UI_LEFT,0)==UI_CHANGED && editor.choice==0);
    assert(ui_editor_key(&editor,UI_UP,0)==UI_CHANGED && editor.choice==2);
    assert(ui_editor_key(&editor,UI_OK_KEY,0)==UI_ACCEPTED);
    assert(ui_editor_value(&editor,&value)==UI_OK && value.number==2);
    assert(editor.original.number==1);
    puts("PASS: native choice drafts remain separate from saved values");

    name.text_maximum=3;value=(UiValue){.text="ABC"};
    assert(ui_editor_begin(&editor,&name,&value)==UI_OK);
    assert(ui_editor_key(&editor,UI_DIGIT_4,0)==UI_FULL);
    assert(strcmp(editor.text,"ABC")==0);
    puts("PASS: a full field reports an error without losing its text");

    UiNavigation nav;
    ui_navigation_begin(&nav,0,(UiTransaction){.context=&saves,.commit=save,.discard=discard});
    assert(ui_navigation_push(&nav,1,42)==UI_CHANGED);
    assert(ui_navigation_focus(&nav,-1,4)==UI_CHANGED && ui_navigation_frame(&nav)->focus==3);
    assert(ui_navigation_push(&nav,2,42)==UI_CHANGED);
    nav.dirty=true;
    assert(ui_navigation_leave(&nav,true)==UI_NEEDS_CONFIRMATION);
    save_result=UI_PENDING;
    assert(ui_navigation_resolve(&nav,UI_SAVE_CHANGES)==UI_PENDING);
    assert(nav.depth==3 && nav.dirty && nav.confirmation);
    save_result=UI_CHANGED;
    assert(ui_navigation_resolve(&nav,UI_SAVE_CHANGES)==UI_BACKEND_FAILED);
    assert(nav.depth==3 && nav.dirty && nav.confirmation);
    save_result=UI_BACKEND_FAILED;
    assert(ui_navigation_resolve(&nav,UI_SAVE_CHANGES)==UI_BACKEND_FAILED);
    assert(nav.depth==3 && nav.dirty && nav.confirmation);
    assert(ui_navigation_resolve(&nav,UI_KEEP_EDITING)==UI_CHANGED && nav.dirty);
    assert(ui_navigation_leave(&nav,false)==UI_NEEDS_CONFIRMATION);
    save_result=UI_OK;
    assert(ui_navigation_resolve(&nav,UI_SAVE_CHANGES)==UI_CHANGED);
    assert(nav.depth==2 && !nav.dirty && ui_navigation_frame(&nav)->focus==3);
    nav.dirty=true;
    assert(ui_navigation_leave(&nav,true)==UI_NEEDS_CONFIRMATION);
    assert(ui_navigation_resolve(&nav,UI_DISCARD_CHANGES)==UI_CHANGED);
    assert(nav.depth==1 && !nav.dirty && discards==1);
    puts("PASS: native dirty guards preserve failed/pending saves, focus and discard");
    UiBinding bindings[UI_ROUTE_COUNT];
    for(unsigned i=0;i<UI_ROUTE_COUNT;i++) bindings[i]=(UiBinding){ui_routes[i].id,activate};
    assert(ui_bindings_validate(bindings,UI_ROUTE_COUNT)==UI_OK);
    bindings[72].activate=NULL;
    assert(ui_bindings_validate(bindings,UI_ROUTE_COUNT)==UI_BACKEND_FAILED);
    bindings[72].activate=activate;
    bindings[120].route=bindings[119].route;
    assert(ui_bindings_validate(bindings,UI_ROUTE_COUNT)==UI_BACKEND_FAILED);
    assert(ui_bindings_validate(bindings,UI_ROUTE_COUNT-1)==UI_BACKEND_FAILED);
    puts("PASS: rewrite cannot activate with a missing, duplicated or unbound route");
    UiInput input;
    UiInputEvent event;
    ui_input_begin(&input);
    assert(ui_input_scan(&input,6,0,&event)==UI_OK && event.kind==UI_INPUT_NONE);
    assert(ui_input_scan(&input,6,20,&event)==UI_OK && event.kind==UI_INPUT_NONE);
    assert(ui_input_scan(&input,0,100,&event)==UI_OK && event.kind==UI_INPUT_NONE);
    assert(ui_input_scan(&input,0,120,&event)==UI_OK && event.kind==UI_INPUT_KEY && event.key==UI_BACK_KEY);
    assert(ui_input_scan(&input,6,200,&event)==UI_OK);
    assert(ui_input_scan(&input,6,220,&event)==UI_OK);
    assert(ui_input_scan(&input,6,819,&event)==UI_OK && event.kind==UI_INPUT_NONE);
    assert(ui_input_scan(&input,6,820,&event)==UI_OK && event.kind==UI_INPUT_HOME);
    assert(ui_input_scan(&input,6,1000,&event)==UI_OK && event.kind==UI_INPUT_NONE);
    assert(ui_input_scan(&input,0x65,1020,&event)==UI_OK);
    assert(ui_input_scan(&input,0,1040,&event)==UI_OK && event.kind==UI_INPUT_NONE);
    assert(ui_input_scan(&input,9,1100,&event)==UI_OK);
    assert(ui_input_scan(&input,9,1120,&event)==UI_OK && event.kind==UI_INPUT_KEY && event.key==UI_LEFT);
    assert(ui_input_scan(&input,6,1200,&event)==UI_OK);
    assert(ui_input_scan(&input,6,1220,&event)==UI_OK);
    assert(ui_input_scan(&input,2,1300,&event)==UI_OK);
    assert(ui_input_scan(&input,2,1320,&event)==UI_OK && event.kind==UI_INPUT_KEY && event.key==UI_BACK_KEY);
    assert(ui_input_scan(&input,2,1340,&event)==UI_OK && event.kind==UI_INPUT_KEY && event.key==UI_UP);
    puts("PASS: native short Back, held Home, release suppression and P1 mapping");
    return 0;
}
