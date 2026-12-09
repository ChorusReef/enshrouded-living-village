#ifndef SOF_PRESET_DIALOG_H
#define SOF_PRESET_DIALOG_H
#include "ui.h"
/* Called on the server tick thread. The Windows thread edits only its local name. */
bool sof_preset_dialog_open(unsigned slot,const char *name);
bool sof_preset_dialog_active(void);
void sof_preset_dialog_cancel(void);
/* Return 1 for Save, -1 for a window creation error, 0 otherwise. */
int sof_preset_dialog_poll(unsigned *slot,char name[SOF_UI_PRESET_NAME_BYTES]);
#define SOF_PRESET_DIALOG_ID 451
#define SOF_PRESET_EDIT_ID 452
#define SOF_PRESET_MESSAGE_ID 453
#endif
