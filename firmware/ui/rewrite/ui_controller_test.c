/* SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 */
#include "ui_controller.h"
#include <assert.h>
#include <stdio.h>

static unsigned tunes,stages,commits,discards,actions;
static uint8_t receiver;
static UiValue staged;
static UiResult commit_result=UI_OK,poll_result=UI_OK,stage_result=UI_OK,action_result=UI_OK;
static uint16_t list_count=4;
static uint8_t list_columns=1;
static UiResult describe_result=UI_OK;
static bool invalid_home;
static UiResult describe(void *ctx,uint16_t route,uint16_t entity,UiPage *page)
{
    (void)ctx;(void)entity;
    if(describe_result!=UI_OK) return describe_result;
    if(route==0 || route==2) *page=(UiPage){.kind=UI_PAGE_LIST,.title=route?"Settings":"Radio",.count=list_count,.columns=list_columns};
    else if(route==1) *page=(UiPage){.kind=UI_PAGE_FIELD,.title="TX Power",.field={.kind=UI_CHOICE,.choices=3},.value={.number=1}};
    else *page=(UiPage){.kind=route==3?UI_PAGE_ACTION:UI_PAGE_INFO,.title="Native route"};
    if(route==0 && invalid_home) page->kind=UI_PAGE_FIELD;
    return UI_OK;
}
static UiResult row(void *ctx,uint16_t route,uint16_t entity,uint16_t index,UiRow *out)
{
    (void)ctx;(void)route;(void)entity;
    *out=(UiRow){.label="Native item",.route=(uint16_t)(index+1),.entity=42};
    return UI_OK;
}
static UiResult stage(void *ctx,uint16_t route,uint16_t entity,const UiValue *value)
{
    (void)ctx;assert(route==1 && entity==42);stages++;staged=*value;return stage_result;
}
static UiResult commit(void *ctx) {(void)ctx;commits++;return commit_result;}
static UiResult discard(void *ctx) {(void)ctx;discards++;return UI_OK;}
static UiResult poll(void *ctx) {(void)ctx;return poll_result;}
static UiResult select_receiver(void *ctx,uint8_t value) {(void)ctx;receiver=value;return UI_OK;}
static UiResult tune(void *ctx,int delta) {(void)ctx;assert(delta==1);tunes++;return UI_OK;}
static UiResult activate(void *ctx,uint16_t route,uint16_t entity)
{
    (void)ctx;assert(route==3 && entity==42);actions++;return action_result;
}

int main(void)
{
    UiBinding bindings[UI_ROUTE_COUNT];
    for(unsigned i=0;i<UI_ROUTE_COUNT;i++) bindings[i]=(UiBinding){ui_routes[i].id,activate};
    UiServices services={.bindings=bindings,.binding_count=UI_ROUTE_COUNT,.describe=describe,.row=row,
        .stage=stage,.commit=commit,.discard=discard,.poll=poll,.select_receiver=select_receiver,.tune=tune};
    UiController ui;
    assert(ui_controller_begin(&ui,&services)==UI_OK);
    assert(ui_controller_key(&ui,UI_DOWN,0)==UI_CHANGED);
    assert(ui_navigation_frame(&ui.navigation)->focus==1 && tunes==0);
    assert(ui_controller_key(&ui,UI_RIGHT,0)==UI_CHANGED && receiver==1);
    assert(ui_navigation_frame(&ui.navigation)->focus==0);
    assert(ui_controller_encoder(&ui,1)==UI_CHANGED && tunes==1);
    assert(ui_controller_key(&ui,UI_OK_KEY,0)==UI_CHANGED && ui.mode==UI_EDIT);
    assert(ui_controller_key(&ui,UI_RIGHT,0)==UI_CHANGED);
    assert(ui_controller_key(&ui,UI_OK_KEY,0)==UI_CHANGED && stages==1 && staged.number==2);
    assert(ui.navigation.dirty && ui.navigation.depth==1);
    assert(ui_controller_home(&ui)==UI_NEEDS_CONFIRMATION);
    assert(ui_controller_key(&ui,UI_DOWN,0)==UI_CHANGED);
    commit_result=UI_PENDING;
    assert(ui_controller_key(&ui,UI_OK_KEY,0)==UI_PENDING && ui.mode==UI_WAIT);
    poll_result=UI_BACKEND_FAILED;
    assert(ui_controller_tick(&ui,0)==UI_BACKEND_FAILED && ui.mode==UI_CONFIRM && ui.navigation.dirty);
    assert(ui_controller_key(&ui,UI_DOWN,0)==UI_CHANGED);
    assert(ui_controller_key(&ui,UI_OK_KEY,0)==UI_CHANGED && discards==1 && !ui.navigation.dirty);
    assert(ui_controller_key(&ui,UI_OK_KEY,0)==UI_CHANGED && ui.mode==UI_EDIT);
    assert(ui_controller_key(&ui,UI_BACK_KEY,0)==UI_CHANGED && stages==1 && !ui.navigation.dirty);
    assert(ui_controller_key(&ui,UI_DIGIT_3,0)==UI_CHANGED);
    assert(ui_controller_key(&ui,UI_OK_KEY,0)==UI_CHANGED && ui.page.kind==UI_PAGE_ACTION && actions==0);
    assert(ui_controller_key(&ui,UI_OK_KEY,0)==UI_CHANGED && actions==1);
    action_result=UI_PENDING;poll_result=UI_PENDING;
    assert(ui_controller_key(&ui,UI_OK_KEY,0)==UI_PENDING && actions==2);
    assert(ui_controller_home(&ui)==UI_PENDING);
    assert(ui_controller_tick(&ui,0)==UI_PENDING);
    poll_result=UI_OK;
    assert(ui_controller_tick(&ui,0)==UI_CHANGED && ui.page.kind==UI_PAGE_ACTION && actions==2);
    assert(ui_controller_home(&ui)==UI_CHANGED);
    assert(ui_controller_key(&ui,UI_DIGIT_1,0)==UI_CHANGED);
    assert(ui_controller_key(&ui,UI_OK_KEY,0)==UI_CHANGED);
    assert(ui_controller_key(&ui,UI_RIGHT,0)==UI_CHANGED);
    assert(ui_controller_home(&ui)==UI_NEEDS_CONFIRMATION);
    assert(ui_controller_key(&ui,UI_BACK_KEY,0)==UI_CHANGED && ui.mode==UI_EDIT && ui.editor.choice==2);
    assert(ui_controller_home(&ui)==UI_NEEDS_CONFIRMATION);
    assert(ui_controller_key(&ui,UI_DOWN,0)==UI_CHANGED);
    stage_result=UI_PENDING;poll_result=UI_BACKEND_FAILED;
    assert(ui_controller_key(&ui,UI_OK_KEY,0)==UI_PENDING);
    assert(ui_controller_tick(&ui,0)==UI_BACKEND_FAILED && ui.mode==UI_CONFIRM && ui.editor.choice==2);
    poll_result=UI_OK;commit_result=UI_PENDING;
    assert(ui_controller_key(&ui,UI_OK_KEY,0)==UI_PENDING);
    assert(ui_controller_tick(&ui,0)==UI_PENDING && ui.navigation.dirty);
    poll_result=UI_BACKEND_FAILED;
    assert(ui_controller_tick(&ui,0)==UI_BACKEND_FAILED && ui.mode==UI_CONFIRM);
    assert(ui_controller_key(&ui,UI_BACK_KEY,0)==UI_CHANGED && ui.mode==UI_EDIT && ui.editor.choice==2);
    assert(ui_controller_home(&ui)==UI_NEEDS_CONFIRMATION);
    assert(ui_controller_key(&ui,UI_DOWN,0)==UI_CHANGED);
    stage_result=UI_OK;commit_result=UI_OK;
    assert(ui_controller_key(&ui,UI_OK_KEY,0)==UI_CHANGED && !ui.navigation.dirty && ui.navigation.depth==1);
    list_columns=2;
    assert(ui_controller_home(&ui)==UI_CHANGED);
    assert(ui_controller_key(&ui,UI_DOWN,0)==UI_CHANGED && ui_navigation_frame(&ui.navigation)->focus==2);
    list_count=0;
    assert(ui_controller_home(&ui)==UI_CHANGED && ui_navigation_frame(&ui.navigation)->focus==0);
    assert(ui_controller_key(&ui,UI_OK_KEY,0)==UI_OK && !ui.navigation.dirty);
    assert(ui_controller_key(&ui,UI_UP,0)==UI_OK);
    list_count=4;
    invalid_home=true;
    assert(ui_controller_begin(&ui,&services)==UI_INVALID && !ui.ready);
    invalid_home=false;describe_result=UI_PENDING;
    assert(ui_controller_begin(&ui,&services)==UI_BACKEND_FAILED && !ui.ready);
    describe_result=UI_OK;
    bindings[167].activate=NULL;
    assert(ui_controller_begin(&ui,&services)==UI_BACKEND_FAILED && !ui.ready);
    puts("PASS: native controller navigation, receiver/tuning separation, field staging, guards, async failure and action confirmation");
    return 0;
}
