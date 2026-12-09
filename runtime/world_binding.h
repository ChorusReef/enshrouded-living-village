#ifndef SOF_WORLD_BINDING_H
#define SOF_WORLD_BINDING_H
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdbool.h>
#include <stdint.h>

#define SOF_WORLD_PATH 1024u
typedef struct {
 bool configured;
 uint16_t slot;
 char identity[33],label[96],content_file[SOF_WORLD_PATH];
 wchar_t save_file[SOF_WORLD_PATH],content_file_w[SOF_WORLD_PATH];
} SofWorldSetup;

/* First portable preview: explicitly configured Local storage only. */
bool sof_world_local_slot(uint16_t slot);
bool sof_world_identity_valid(const char *identity);
bool sof_world_saved_games(wchar_t *out,size_t capacity);
bool sof_world_load(const wchar_t *module_directory,uint16_t slot,SofWorldSetup *out);
bool sof_world_verify_header(const SofWorldSetup *world);
#endif
