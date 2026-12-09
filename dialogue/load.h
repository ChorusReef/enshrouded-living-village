#ifndef DND_LOAD_H
#define DND_LOAD_H
#include "packs.h"
#include <wchar.h>
bool dnd_load_library(const wchar_t *folder, DndLibrary *library, DndDiagnostic diagnostic);
bool dnd_create_personal_file(const wchar_t *folder, DndDiagnostic diagnostic);
#endif
