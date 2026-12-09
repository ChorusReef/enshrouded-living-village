#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wchar.h>
#include <string.h>
#include "preset_dialog.h"

/* The EMF server callback must return immediately; it is also the only thread
   that may submit a resulting rename. One native Windows dialog at a time. */
static struct {
    HANDLE thread;
    volatile LONG cancel;
    HMODULE module;
    HWND owner;
    unsigned slot;
    wchar_t initial[SOF_UI_PRESET_NAME_BYTES];
    char name[SOF_UI_PRESET_NAME_BYTES];
} prompt;

static INT_PTR CALLBACK dialog_proc(HWND window,UINT msg,WPARAM wp,LPARAM lp){
    (void)lp;
    if(msg==WM_INITDIALOG){
        wchar_t title[64];
        swprintf(title,64,L"Rename preset %u",prompt.slot);
        SetWindowTextW(window,title);
        HWND edit=GetDlgItem(window,SOF_PRESET_EDIT_ID);
        SendMessageW(edit,EM_SETLIMITTEXT,SOF_UI_PRESET_NAME_BYTES-1,0);
        SetWindowTextW(edit,prompt.initial);
        SendMessageW(edit,EM_SETSEL,0,-1);
        SetFocus(edit);
        if(!SetTimer(window,1,150,NULL))EndDialog(window,IDCANCEL);
        return FALSE;
    }
    if(msg==WM_CLOSE||(msg==WM_TIMER&&InterlockedCompareExchange(&prompt.cancel,0,0))){
        EndDialog(window,IDCANCEL);return TRUE;
    }
    if(msg!=WM_COMMAND)return FALSE;
    if(LOWORD(wp)==IDCANCEL){EndDialog(window,IDCANCEL);return TRUE;}
    if(LOWORD(wp)!=IDOK)return FALSE;
    wchar_t name[SOF_UI_PRESET_NAME_BYTES];
    GetDlgItemTextW(window,SOF_PRESET_EDIT_ID,name,SOF_UI_PRESET_NAME_BYTES);
    if(!*name||!WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,name,-1,prompt.name,sizeof prompt.name,NULL,NULL)){
        SetDlgItemTextW(window,SOF_PRESET_MESSAGE_ID,L"Enter a short name that fits.");
        return TRUE;
    }
    EndDialog(window,IDOK);return TRUE;
}

static DWORD WINAPI dialog_thread(LPVOID unused){
    (void)unused;
    INT_PTR result=DialogBoxParamW(prompt.module,MAKEINTRESOURCEW(SOF_PRESET_DIALOG_ID),prompt.owner,dialog_proc,0);
    FreeLibraryAndExitThread(prompt.module,result==IDOK?1u:result==-1?2u:0u);
}
static BOOL CALLBACK find_game_window(HWND window,LPARAM out){
    DWORD pid=0;GetWindowThreadProcessId(window,&pid);
    if(pid!=GetCurrentProcessId()||!IsWindowVisible(window)||GetWindow(window,GW_OWNER)||
       (GetWindowLongPtrW(window,GWL_EXSTYLE)&WS_EX_TOOLWINDOW))return TRUE;
    *(HWND *)out=window;return FALSE;
}
bool sof_preset_dialog_open(unsigned slot,const char *name){
    if(prompt.thread||!slot||slot>SOF_UI_PRESET_COUNT||!name)return false;
    if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,name,-1,prompt.initial,SOF_UI_PRESET_NAME_BYTES))return false;
    HWND owner=GetForegroundWindow();DWORD pid=0;GetWindowThreadProcessId(owner,&pid);
    if(!owner||pid!=GetCurrentProcessId()){
        /* A compatibility window may have the foreground. Parent the dialog
           to the game in that case; never disable a different application. */
        owner=NULL;EnumWindows(find_game_window,(LPARAM)&owner);
    }
    if(!owner)return false;
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,(LPCWSTR)(uintptr_t)&dialog_thread,&prompt.module))return false;
    prompt.slot=slot;prompt.owner=owner;prompt.cancel=0;prompt.name[0]=0;
    prompt.thread=CreateThread(NULL,0,dialog_thread,NULL,0,NULL);
    if(!prompt.thread)FreeLibrary(prompt.module);
    return prompt.thread!=NULL;
}
bool sof_preset_dialog_active(void){return prompt.thread!=NULL;}
void sof_preset_dialog_cancel(void){if(prompt.thread)InterlockedExchange(&prompt.cancel,1);}
int sof_preset_dialog_poll(unsigned *slot,char name[SOF_UI_PRESET_NAME_BYTES]){
    if(!prompt.thread||WaitForSingleObject(prompt.thread,0)!=WAIT_OBJECT_0)return 0;
    DWORD code=0;GetExitCodeThread(prompt.thread,&code);
    CloseHandle(prompt.thread);prompt.thread=NULL;
    if(InterlockedCompareExchange(&prompt.cancel,0,0))return 0;
    if(code==2)return -1;
    if(code!=1)return 0;
    *slot=prompt.slot;memcpy(name,prompt.name,sizeof prompt.name);
    return 1;
}
