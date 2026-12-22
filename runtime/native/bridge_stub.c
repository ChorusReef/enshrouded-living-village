/* Native-only link smoke test. Production links the controller's implementation. */
#include "runtime_api.h"
void sof_native_external_tick(EmfWorld*w){(void)w;}
bool sof_native_external_text_entry(void){return false;}
bool sof_native_external_request_seat(EmfWorld*w,uint32_t npc,uint32_t chair){(void)w;(void)npc;(void)chair;return false;}
void sof_native_external_fault(EmfWorld*w,uint32_t code,const char *stage){(void)w;(void)code;(void)stage;}
void sof_native_external_load(void){}

void sof_native_external_prepare(void){}
bool sof_native_external_needs_roster(void){return false;}
