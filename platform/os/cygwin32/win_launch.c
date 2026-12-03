/*+===================================================================
  File:      win_launch.c

  Summary:   Implements win launch support for host-platform configuration and integration.

  Classes:   None.

  Functions: ROMlib_launch_native_app, ROMlib_win_choose_translation, ROMlib_win_relaunch,
             ROMlib_win_translation_preference

  Origin:    Existing repository source in executor/src/config/os/cygwin32; original attribution and provenance comments
             are preserved below.

  Copyright and Legal notices: File-specific notices, where present, are retained below. License reference: COPYING.
===================================================================+*/

/* Copyright 2001 by Abacus Research and
 * Development, Inc.  All rights reserved.
 */

#define USE_WINDOWS_NOT_MAC_TYPEDEFS_AND_DEFINES

#include "rsys/common.h"
#include "rsys/error.h"
#include "rsys/float_fcw.h"
#include "rsys/user_profile.h"
#include "rsys/configprefs.h"

#include <windows.h>
#include <shlwapi.h>
#include <commctrl.h>
#include <stdbool.h>
#include <ctype.h>

#include "win_win.h"
#include "win_temp.h"

enum { noErr = 0, paramErr = -50 };

/* Preserve the guest floating-point state across the native modal loop. */
int ROMlib_win_choose_translation(const uint32* types, const uint32* providers, unsigned count)
{
    enum { limit = 32 };
    if (!count || count > limit)
        return -2;
    TASKDIALOG_BUTTON choices[limit];
    WCHAR labels[limit][40];
    for (unsigned i = 0; i < count; ++i) {
        WCHAR type[5] = {0}, provider[5] = {0};
        for (unsigned byte = 0; byte < 4; ++byte) {
            const unsigned shift = (3 - byte) * 8;
            const unsigned t = (types[i] >> shift) & 255, p = (providers[i] >> shift) & 255;
            type[byte] = t >= 32 && t <= 126 ? t : '?';
            provider[byte] = p >= 32 && p <= 126 ? p : '?';
        }
        swprintf(labels[i], 40, L"%ls (%ls)", type, provider);
        choices[i] = (TASKDIALOG_BUTTON){100 + (int)i, labels[i]};
    }
    TASKDIALOGCONFIG dialog = {0};
    dialog.cbSize = sizeof dialog;
    dialog.hwndParent = cygwin_sdlwindow();
    dialog.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_SIZE_TO_CONTENT;
    dialog.dwCommonButtons = TDCBF_OK_BUTTON | TDCBF_CANCEL_BUTTON;
    dialog.pszWindowTitle = L"File Translation";
    dialog.pszMainInstruction = L"Choose a format for this document";
    dialog.cRadioButtons = count;
    dialog.pRadioButtons = choices;
    dialog.nDefaultRadioButton = 100;
    const uint32 saved_fpu = ROMlib_get_fcw_fsw();
    int button = 0, selected = 0;
    const HRESULT result = TaskDialogIndirect(&dialog, &button, &selected, NULL);
    ROMlib_set_fcw_fsw(saved_fpu);
    if (FAILED(result))
        return -2;
    return button == IDOK && selected >= 100 && (unsigned)(selected - 100) < count ? selected - 100 : -1;
}

uint32 ROMlib_win_translation_preference(uint32 application, uint32 source_type, uint32 source_creator, uint32 target)
{
    if (!application)
        return 0;
    char profile[32768], key[32], value[12];
    if (!romaw_profile_path("ROMAW.prefs", profile, sizeof profile, NULL, 0))
        return 0;
    snprintf(key, sizeof key, "%08lx-%08lx-%08lx", (unsigned long)application, (unsigned long)source_type,
             (unsigned long)source_creator);
    if (target) {
        snprintf(value, sizeof value, "%08lx", (unsigned long)target);
        return config_prefs_set(profile, "FileTranslation", key, value) ? target : 0;
    }
    if (config_prefs_get(profile, "FileTranslation", key, value, sizeof value) != 8)
        return 0;
    char* end;
    const unsigned long stored = strtoul(value, &end, 16);
    return end == value + 8 ? stored : 0;
}

int ROMlib_win_portable_battery_status(unsigned char* status, unsigned char* power)
{
    SYSTEM_POWER_STATUS host;
    if (!GetSystemPowerStatus(&host) || host.ACLineStatus == 255)
        return 0;
    static unsigned char previous_ac = 255;
    const bool present = host.BatteryFlag != 255 && !(host.BatteryFlag & 128);
    const bool ac = host.ACLineStatus == 1;
    const bool changed = previous_ac != 255 && previous_ac != host.ACLineStatus;
    previous_ac = host.ACLineStatus;
    *status = (ac ? 1 : 0) | (present && (host.BatteryFlag & 8) ? 2 : 0) |
              (present && (host.BatteryFlag & 6) ? 16 : 0) | (changed ? 32 : 0);
    /* Portable reports hundredths of a volt above 5.12 V. Scale the
       host's charge estimate over the virtual battery's 5.12-7.20 V range. */
    *power = present && host.BatteryLifePercent <= 100 ?
        (host.BatteryLifePercent * 208u + 50u) / 100u : 0;
    return 1;
}

static bool help_html_path(const char* filename)
{
    if (!filename || !filename[0] || filename[1] != ':' || (filename[2] != '\\' && filename[2] != '/'))
        return false;
    const char* extension = strrchr(filename, '.');
    if (!extension || (_stricmp(extension, ".html") && _stricmp(extension, ".htm")))
        return false;
    const DWORD attributes = GetFileAttributesA(filename);
    if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY))
        return false;
    return true;
}

int ROMlib_win_open_help_page(const char* filename, const char* anchor)
{
    if (!help_html_path(filename))
        return 0;
    char target[8192];
    const char* page = filename;
    if (anchor && *anchor) {
        DWORD length = sizeof target;
        if (FAILED(UrlCreateFromPathA(filename, target, &length, 0)))
            return 0;
        const size_t base = strlen(target);
        const size_t available = sizeof target - base;
        if (available < 2 || strlen(anchor) > (available - 2) / 3)
            return 0;
        char* output = target + base;
        *output++ = '#';
        static const char hex[] = "0123456789ABCDEF";
        for (const unsigned char* byte = (const unsigned char*)anchor; *byte; ++byte) {
            const unsigned char value = *byte;
            if ((value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z') ||
                (value >= '0' && value <= '9') || value == '-' || value == '_' || value == '.' || value == '~')
                *output++ = value;
            else {
                *output++ = '%';
                *output++ = hex[value >> 4];
                *output++ = hex[value & 15];
            }
        }
        *output = 0;
        page = target;
    }
    HINSTANCE result = ShellExecuteA(cygwin_sdlwindow(), "open", page, NULL, NULL, SW_SHOWNORMAL);
    return (intptr_t)result > 32;
}

static char* help_read_html(const char* filename, size_t* budget)
{
    FILE* stream = fopen(filename, "rb");
    if (!stream)
        return NULL;
    enum { maximum_html_size = 4 * 1024 * 1024 };
    long length = 0;
    if (!fseek(stream, 0, SEEK_END))
        length = ftell(stream);
    char* html = length > 0 && length <= maximum_html_size && (size_t)length <= *budget && !fseek(stream, 0, SEEK_SET) ?
        malloc((size_t)length + 1) : NULL;
    if (!html) {
        fclose(stream);
        return NULL;
    }
    const size_t read = fread(html, 1, length, stream);
    fclose(stream);
    html[read] = 0;
    *budget -= read;
    return html;
}

static bool help_has_anchor(const char* html, const char* anchor)
{
    const size_t anchor_length = strlen(anchor);
    bool found = false;
    for (const char* cursor = html; !found && (cursor = strchr(cursor, '<'));) {
        ++cursor;
        if (!strncmp(cursor, "!--", 3)) {
            const char* end = strstr(cursor + 3, "-->");
            if (!end)
                break;
            cursor = end + 3;
            continue;
        }
        const char* tag = cursor;
        while (isalnum((unsigned char)*cursor) || *cursor == '-')
            ++cursor;
        if (cursor == tag)
            continue;
        const size_t tag_length = cursor - tag;
        const bool link = tag_length == 1 && (*tag == 'a' || *tag == 'A');
        while (*cursor && *cursor != '>' && *cursor != '<') {
            const char* attribute = cursor;
            while (isalnum((unsigned char)*cursor) || *cursor == '-' || *cursor == ':')
                ++cursor;
            const size_t name_length = cursor - attribute;
            if (!name_length) {
                ++cursor;
                continue;
            }
            while (isspace((unsigned char)*cursor))
                ++cursor;
            if (*cursor != '=')
                continue;
            do {
                ++cursor;
            } while (isspace((unsigned char)*cursor));
            int quote = 0;
            if (*cursor == '"' || *cursor == 39)
                quote = *cursor++;
            const char* value = cursor;
            while (*cursor && (quote ? *cursor != quote :
                               !isspace((unsigned char)*cursor) && *cursor != '>' && *cursor != '<'))
                ++cursor;
            const bool anchor_attribute = (name_length == 2 && !_strnicmp(attribute, "id", 2)) ||
                                          (link && name_length == 4 && !_strnicmp(attribute, "name", 4));
            if (anchor_attribute && (size_t)(cursor - value) == anchor_length && !memcmp(value, anchor, anchor_length)) {
                found = true;
                break;
            }
            if (quote && *cursor == quote)
                ++cursor;
        }
        if (!found && *cursor == '>' && (tag_length == 6 && !_strnicmp(tag, "script", 6))) {
            const char* end = StrStrIA(cursor + 1, "</script");
            if (!end)
                break;
            cursor = end + 2;
        }
    }
    return found;
}

typedef bool (*help_file_visitor)(const char* path, const char* html, void* context);

static bool help_search_tree(const char* directory, unsigned depth, unsigned* entries, size_t* bytes,
                             help_file_visitor visit, void* context)
{
    char path[MAX_PATH];
    int count = snprintf(path, sizeof path, "%s/*", directory);
    if (count < 0 || (size_t)count >= sizeof path)
        return false;
    WIN32_FIND_DATAA entry;
    HANDLE files = FindFirstFileA(path, &entry);
    if (files == INVALID_HANDLE_VALUE)
        return false;
    bool found = false;
    do {
        if (!*entries || !*bytes)
            break;
        --*entries;
        if (entry.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)
            continue;
        if (!strcmp(entry.cFileName, ".") || !strcmp(entry.cFileName, ".."))
            continue;
        count = snprintf(path, sizeof path, "%s/%s", directory, entry.cFileName);
        if (count < 0 || (size_t)count >= sizeof path)
            continue;
        if (entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            found = depth && help_search_tree(path, depth - 1, entries, bytes, visit, context);
        else if (help_html_path(path)) {
            char* html = help_read_html(path, bytes);
            if (html) {
                found = visit(path, html, context);
                free(html);
            }
        }
    } while (!found && FindNextFileA(files, &entry));
    FindClose(files);
    return found;
}

static bool help_local_directory(const char* directory)
{
    return directory && directory[0] && directory[1] == ':' &&
           (directory[2] == 92 || directory[2] == '/');
}

static bool help_visit_anchor(const char* path, const char* html, void* context)
{
    const char* anchor = context;
    return help_has_anchor(html, anchor) && ROMlib_win_open_help_page(path, anchor);
}

int ROMlib_win_find_help_anchor(const char* directory, const char* anchor)
{
    if (!help_local_directory(directory) || !anchor || !*anchor)
        return 0;
    unsigned entries = 4096;
    size_t bytes = 64 * 1024 * 1024;
    return help_search_tree(directory, 12, &entries, &bytes, help_visit_anchor, (void*)anchor);
}

typedef struct {
    const char* query;
    unsigned count;
    char* paths[128];
} help_search_results;

static bool help_visit_text(const char* path, const char* html, void* context)
{
    help_search_results* results = context;
    size_t length = strlen(html);
    char* text = malloc(length + 1);
    if (!text)
        return false;
    char* out = text;
    for (const char* cursor = html; *cursor;) {
        if (!strncmp(cursor, "<!--", 4)) {
            const char* end = strstr(cursor + 4, "-->");
            if (!end)
                break;
            cursor = end + 3;
        }
        else if (*cursor == '<') {
            const char* end = strchr(cursor, '>');
            if (!end)
                break;
            if (!_strnicmp(cursor, "<script", 7) || !_strnicmp(cursor, "<style", 6)) {
                const char* close = StrStrIA(end + 1, _strnicmp(cursor, "<script", 7) ? "</style" : "</script");
                if (!close || !(end = strchr(close, '>')))
                    break;
            }
            *out++ = ' ';
            cursor = end + 1;
        }
        else {
            const unsigned char value = *cursor++;
            if (!isspace(value))
                *out++ = value;
            else if (out != text && out[-1] != ' ')
                *out++ = ' ';
        }
    }
    *out = 0;
    const bool matched = StrStrIA(text, results->query) != NULL;
    free(text);
    if (!matched)
        return false;
    char* filename = strdup(path);
    if (!filename)
        return true;
    results->paths[results->count++] = filename;
    return results->count == sizeof results->paths / sizeof results->paths[0];
}

static char help_index[MAX_PATH];

static void discard_help_index(void)
{
    if (*help_index)
        DeleteFileA(help_index);
}

static bool help_escape(FILE* stream, const char* value)
{
    for (; *value; ++value) {
        const char* escaped = NULL;
        switch (*value) {
        case '&': escaped = "&amp;"; break;
        case '<': escaped = "&lt;"; break;
        case '>': escaped = "&gt;"; break;
        case '"': escaped = "&quot;"; break;
        default: break;
        }
        if (escaped ? fputs(escaped, stream) == EOF : fputc((unsigned char)*value, stream) == EOF)
            return false;
    }
    return true;
}

int ROMlib_win_open_help_index(const char* const* titles, const char* const* filenames, unsigned count)
{
    if (!count)
        return 0;
    char* directory = win_temp();
    char temporary[MAX_PATH] = {0}, output[MAX_PATH];
    if (!directory)
        return 0;
    const bool created = GetTempFileNameA(directory, "RMA", 0, temporary) != 0;
    free(directory);
    if (!created)
        return 0;
    const int needed = snprintf(output, sizeof output, "%s.html", temporary);
    if (needed < 0 || (size_t)needed >= sizeof output || !MoveFileA(temporary, output)) {
        DeleteFileA(temporary);
        return 0;
    }
    FILE* stream = fopen(output, "wb");
    if (!stream) {
        DeleteFileA(output);
        return 0;
    }
    bool ok = fputs("<!doctype html><meta charset=utf-8><title>Help Center</title><h1>Help Center</h1><ul>", stream) >= 0;
    unsigned linked = 0;
    for (unsigned i = 0; ok && i < count; ++i) {
        char url[8192];
        DWORD size = sizeof url;
        if (!help_html_path(filenames[i]) || FAILED(UrlCreateFromPathA(filenames[i], url, &size, 0)))
            continue;
        ok = fputs("<li><a href=", stream) >= 0 && fputc('"', stream) != EOF && help_escape(stream, url) &&
             fputc('"', stream) != EOF && fputc('>', stream) != EOF && help_escape(stream, titles[i]) &&
             fputs("</a></li>", stream) >= 0;
        linked += ok;
    }
    ok = ok && fputs("</ul>", stream) >= 0;
    const int closed = fclose(stream);
    if (!ok || closed || !linked || !ROMlib_win_open_help_page(output, NULL)) {
        DeleteFileA(output);
        return 0;
    }
    if (!*help_index)
        atexit(discard_help_index);
    else
        discard_help_index();
    strcpy(help_index, output);
    return 1;
}

int ROMlib_win_search_help(const char* const* directories, unsigned count, const char* query)
{
    help_search_results results = {.query = query};
    if (!query || !*query)
        return 0;
    unsigned entries = 4096;
    size_t bytes = 64 * 1024 * 1024;
    for (unsigned i = 0; i < count; ++i)
        if (help_local_directory(directories[i]) &&
            help_search_tree(directories[i], 12, &entries, &bytes, help_visit_text, &results))
            break;
    const char* titles[128];
    for (unsigned i = 0; i < results.count; ++i) {
        const char* slash = strrchr(results.paths[i], '/');
        titles[i] = slash ? slash + 1 : results.paths[i];
    }
    const int shown = ROMlib_win_open_help_index(titles, (const char* const*)results.paths, results.count);
    for (unsigned i = 0; i < results.count; ++i)
        free(results.paths[i]);
    return shown;
}

/* Quote each document for Windows argument parsing. Backslashes before a
 * quote or the closing quote must be doubled. Normalize host separators
 * before quoting so a final slash cannot escape the closing quote. */
static char* construct_arguments(int count, char** filenames, int normalize)
{
    size_t capacity = 1;
    char *result, *out;
    int i;

    for (i = 0; i < count; ++i) {
        size_t length;
        if (!filenames[i])
            return NULL;
        length = strlen(filenames[i]);
        if (capacity > (size_t)-1 - 3 || length > ((size_t)-1 - capacity - 3) / 2)
            return NULL;
        capacity += length * 2 + 3;
    }
    result = malloc(capacity);
    if (!result)
        return NULL;
    out = result;
    for (i = 0; i < count; ++i) {
        const unsigned char* p = (const unsigned char*)filenames[i];
        size_t slashes = 0;
        if (i)
            *out++ = ' ';
        *out++ = '"';
        for (;; ++p) {
            unsigned char c = normalize && *p == '/' ? '\\' : *p;
            size_t emit;
            if (c == '\\') {
                ++slashes;
                continue;
            }
            emit = (c == '"' || !c) ? slashes * 2 : slashes;
            while (emit--)
                *out++ = '\\';
            slashes = 0;
            if (!c)
                break;
            if (c == '"')
                *out++ = '\\';
            *out++ = c;
        }
        *out++ = '"';
    }
    *out = 0;
    return result;
}

static char* construct_command_line(int count, char** filenames)
{
    return construct_arguments(count, filenames, 1);
}

/* Supply launch-only values in a private child environment. No handles are
   inherited, and the parent's environment is never modified. */
static char* ecf_environment(int system, int application)
{
    char *source = GetEnvironmentStringsA(), *result, *out;
    const char* p;
    size_t length = 1;
    int n;
    if (!source)
        return NULL;
    for (p = source; *p; p += strlen(p) + 1) {
        size_t item = strlen(p) + 1;
        if (length > SIZE_MAX - 256 - item) {
            FreeEnvironmentStringsA(source);
            return NULL;
        }
        length += item;
    }
    result = malloc(length + 256);
    if (!result) {
        FreeEnvironmentStringsA(source);
        return NULL;
    }
    out = result;
    for (p = source; *p; p += strlen(p) + 1)
        if (_strnicmp(p, "ROMAW_ECF_SYSZONE=", sizeof "ROMAW_ECF_SYSZONE=" - 1) &&
            _strnicmp(p, "ROMAW_ECF_APPLZONE=", sizeof "ROMAW_ECF_APPLZONE=" - 1) &&
            _strnicmp(p, "ROMAW_ECF_BROWSER=", sizeof "ROMAW_ECF_BROWSER=" - 1)) {
            size_t size = strlen(p) + 1;
            memcpy(out, p, size);
            out += size;
        }
    FreeEnvironmentStringsA(source);
    n = sprintf(out, "ROMAW_ECF_SYSZONE=%d", system);
    out += n + 1;
    n = sprintf(out, "ROMAW_ECF_APPLZONE=%d", application);
    out += n + 1;
    *out = 0;
    return result;
}

int ROMlib_win_relaunch(int count, char** arguments, int system, int application)
{
    char *command = NULL, *environment = NULL, *executable = NULL;
    STARTUPINFOA startup = {0};
    PROCESS_INFORMATION process = {0};
    DWORD capacity = 512, length;
    int result = 0;
    if (count <= 0 || !arguments || !arguments[0] || system <= 0 || application <= 0)
        return 0;
    for (;;) {
        executable = malloc(capacity);
        if (!executable)
            goto done;
        length = GetModuleFileNameA(NULL, executable, capacity);
        if (length && length < capacity - 1)
            break;
        free(executable);
        executable = NULL;
        if (!length || capacity >= 32768)
            goto done;
        capacity *= 2;
    }
    command = construct_arguments(count, arguments, 0);
    environment = ecf_environment(system, application);
    if (!command || !environment)
        goto done;
    startup.cb = sizeof startup;
    result = !!CreateProcessA(executable, command, NULL, NULL, FALSE, 0, environment, NULL, &startup, &process);
    if (result) {
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
done:
    free(command);
    free(environment);
    free(executable);
    return result;
}

/*
 * NOTE: when you use ROMAW to launch a native application under win32,
 * the files involved all have to be .lnk files.  This is ugly.
 */

PUBLIC int ROMlib_launch_native_app(int n_filenames, char** filenames)
{
    HINSTANCE hi;
    size_t length;
    char *command_buf, *args_buf, *p;

    if (n_filenames <= 0 || !filenames || !filenames[0] || !*filenames[0])
        return paramErr;
    length = strlen(filenames[0]);
    if (length == (size_t)-1)
        return paramErr;
    command_buf = malloc(length + 1);
    if (!command_buf)
        return paramErr;
    memcpy(command_buf, filenames[0], length + 1);
    for (p = command_buf; *p; ++p)
        if (*p == '/')
            *p = '\\';
    args_buf = construct_command_line(n_filenames - 1, filenames + 1);
    if (!args_buf) {
        free(command_buf);
        return paramErr;
    }
    hi = ShellExecuteA(cygwin_sdlwindow(), NULL, command_buf, args_buf, NULL, SW_SHOWNORMAL);
    free(args_buf);
    free(command_buf);
    return (INT_PTR)hi > 32 ? noErr : paramErr;
}
