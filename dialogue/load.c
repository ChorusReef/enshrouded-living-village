#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "load.h"

typedef struct { wchar_t *path; char *name; } PackPath;
static int compare_paths(const void *a, const void *b) {
    return strcmp(((const PackPath *)a)->name, ((const PackPath *)b)->name);
}
static char *utf8_name(const wchar_t *name) {
    int size = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, name, -1, NULL, 0, NULL, NULL);
    if (!size) return NULL;
    char *text = malloc((size_t)size);
    if (text && !WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, name, -1, text, size, NULL, NULL)) {
        free(text); return NULL;
    }
    return text;
}
static bool load_file(const PackPath *file, DndLibrary *library, DndDiagnostic diagnostic, bool personal) {
    FILE *input = _wfopen(file->path, L"rb");
    if (!input) { diagnostic(file->name, 0, "Could not open pack"); return true; }
    if (fseek(input, 0, SEEK_END)) { fclose(input); return false; }
    long length = ftell(input);
    if (length < 0 || length > 16 * 1024 * 1024 || fseek(input, 0, SEEK_SET)) {
        fclose(input); diagnostic(file->name, 0, "Unreadable pack or file exceeds 16 MiB"); return true;
    }
    char *bytes = malloc((size_t)length + 1);
    if (!bytes) { fclose(input); return false; }
    size_t read = fread(bytes, 1, (size_t)length, input);
    fclose(input);
    bool success = true;
    if (read != (size_t)length) diagnostic(file->name, 0, "Pack changed while reading");
    else {
        DndLibrary pack = {0};
        bool parsed = personal ? dnd_parse_personal(bytes, read, library, &pack, diagnostic) :
            dnd_parse(bytes, read, file->name, &pack, diagnostic);
        if (parsed) {
            success = dnd_merge(library, &pack);
            dnd_free(&pack);
        }
    }
    free(bytes);
    return success;
}
static bool load_folder(const wchar_t *folder, DndLibrary *library, DndDiagnostic diagnostic) {
    wchar_t pattern[32768];
    if (swprintf(pattern, 32768, L"%ls\\*.dialogue.txt", folder) < 0) return false;
    WIN32_FIND_DATAW data;
    HANDLE search = FindFirstFileW(pattern, &data);
    if (search == INVALID_HANDLE_VALUE) {
        DWORD error = GetLastError();
        if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) return true;
        diagnostic("packs", 0, "Could not enumerate pack folder");
        return false;
    }
    PackPath *paths = NULL;
    size_t count = 0;
    bool success = true;
    do {
        if (data.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) continue;
        /* Match Lua's case-sensitive suffix rule on Windows too. */
        size_t length = wcslen(data.cFileName), suffix = wcslen(L".dialogue.txt");
        if (length < suffix || wcscmp(data.cFileName + length - suffix, L".dialogue.txt")) continue;
        size_t size = wcslen(folder) + length + 2;
        wchar_t *full = malloc(size * sizeof *full);
        char *name = utf8_name(data.cFileName);
        if (!full || !name) { free(full); free(name); success = false; break; }
        swprintf(full, size, L"%ls\\%ls", folder, data.cFileName);
        PackPath *grown = realloc(paths, (count + 1) * sizeof *grown);
        if (!grown) { free(full); free(name); success = false; break; }
        paths = grown;
        paths[count++] = (PackPath){full, name};
    } while (FindNextFileW(search, &data));
    DWORD result = GetLastError();
    FindClose(search);
    if (result != ERROR_NO_MORE_FILES) success = false;
    if (success) {
        qsort(paths, count, sizeof *paths, compare_paths);
        for (size_t i = 0; i < count; i++) {
            if (!load_file(&paths[i], library, diagnostic, false)) { success = false; break; }
        }
    }
    for (size_t i = 0; i < count; i++) { free(paths[i].path); free(paths[i].name); }
    free(paths);
    return success;
}

bool dnd_load_library(const wchar_t *folder, DndLibrary *library, DndDiagnostic diagnostic) {
    wchar_t path[32768];
    if (swprintf(path, 32768, L"%ls\\defaults", folder) < 0 ||
        !load_folder(path, library, diagnostic)) return false;
    if (swprintf(path, 32768, L"%ls\\MY_DIALOGUE.txt", folder) < 0) return false;
    DWORD attributes = GetFileAttributesW(path);
    if (attributes != INVALID_FILE_ATTRIBUTES) {
        if (attributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))
            diagnostic("MY_DIALOGUE.txt", 0, "Expected a regular text file");
        else {
            PackPath file = {path, "MY_DIALOGUE.txt"};
            if (!load_file(&file, library, diagnostic, true)) return false;
        }
    } else if (GetLastError() != ERROR_FILE_NOT_FOUND && GetLastError() != ERROR_PATH_NOT_FOUND) {
        diagnostic("MY_DIALOGUE.txt", 0, "Could not access the file");
    }
    return swprintf(path, 32768, L"%ls\\packs", folder) >= 0 &&
        load_folder(path, library, diagnostic);
}

bool dnd_create_personal_file(const wchar_t *folder, DndDiagnostic diagnostic) {
    wchar_t destination[32768], starter[32768];
    if (swprintf(destination, 32768, L"%ls\\MY_DIALOGUE.txt", folder) < 0 ||
        swprintf(starter, 32768, L"%ls\\defaults\\MY_DIALOGUE.txt", folder) < 0) return false;
    if (GetFileAttributesW(destination) != INVALID_FILE_ATTRIBUTES ||
        CopyFileW(starter, destination, TRUE)) return true;
    DWORD error = GetLastError();
    if (error == ERROR_FILE_EXISTS || error == ERROR_ALREADY_EXISTS) return true;
    diagnostic("MY_DIALOGUE.txt", 0, "Could not create the file; copy defaults/MY_DIALOGUE.txt into the mod folder");
    return false;
}
