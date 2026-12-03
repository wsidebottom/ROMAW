/*+===================================================================
  File:      apple_help.h

  Summary:   Opens local Help pages supplied as Carbon file URLs.

  Classes:   None.

  Functions: Static AppleHelpLib page adapter.

  Origin:    AppleHelp.h from Universal Interfaces 3.4.2.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_APPLE_HELP_H
#define ROMAW_CARBON_APPLE_HELP_H

#include "rsys/ecf.h"
#include "cfw_internal.h"

enum { apple_help_internal_error = -10790 };

static int apple_help_saved(ROMlib_carbon_ppc_frame* call, const char* name, OSErr status)
{
    ROMlib_carbon_reference original;
    if (ROMlib_carbon_load_reference("AppleHelpLib", name, &original))
        return ROMlib_carbon_invoke_frame(original.function, call);
    return font_result(call, status);
}

typedef struct apple_help_book {
    struct apple_help_book* next;
    uint32_t root;
    char title[256];
    char homepage[256];
} apple_help_book;

static apple_help_book* apple_help_books;

static apple_help_book* apple_help_find_book(const char* title)
{
    for (apple_help_book* book = apple_help_books; book; book = book->next)
        if (!strcmp(book->title, title))
            return book;
    return NULL;
}

static bool apple_help_component(const char* text)
{
    return *text && strcmp(text, ".") && strcmp(text, "..") && !strpbrk(text, ":/\\\\?#%");
}

static uint32_t apple_help_cfstring(const char* text)
{
    const size_t size = strlen(text) + 1;
    Ptr bytes = NewPtr(size);
    if (!bytes)
        return 0;
    memcpy(bytes, text, size);
    const uint32_t string = ROMlib_cfstring_cstring(0, US_TO_SYN68K(bytes), 0x08000100);
    DisposPtr(bytes);
    return string;
}

static bool apple_help_book_value(void* bundle, const char* name, char* output, size_t capacity)
{
    const uint32_t key = apple_help_cfstring(name);
    if (!key)
        return false;
    void* string = ROMlib_carbon_cf_bundle_info_value(bundle, SYN68K_TO_US(key));
    const bool read = string && ROMlib_carbon_cf_string_c(string, output, capacity, 0x08000100);
    ROMlib_carbon_cf_release(SYN68K_TO_US(key));
    return read;
}

static char* apple_help_host_path(const ROMlib_carbon_ppc_frame* call, uint32_t url);

static int carbon_AHRegisterHelpBook(ROMlib_carbon_ppc_frame* call)
{
    const void* directory = call->words[0] ? ROMlib_carbon_try_guest_memory(call->words[0], 80, 0) : NULL;
    if (!directory)
        return font_result(call, paramErr);
    _Alignas(256) Byte path[1024];
    ROMlib_carbon_ppc_frame make_path = *call;
    make_path.words[1] = US_TO_SYN68K(path);
    make_path.words[2] = sizeof path;
    void* url = NULL;
    if (ROMlib_carbon_fs_ref(&make_path, carbon_fs_ref_make_path) && !make_path.words[0]) {
        const uint32_t text = ROMlib_cfstring_cstring(0, make_path.words[1], 0);
        if (text) {
            const uint32_t arguments[] = {0, text, 1, TRUE};
            uint32_t address = 0;
            if (cfp_call("CFURLCreateWithFileSystemPath", arguments, NELEM(arguments), &address))
                url = SYN68K_TO_US_CHECK0(address);
            ROMlib_carbon_cf_release(SYN68K_TO_US(text));
        }
    }
    void* bundle = url ? ROMlib_carbon_cf_bundle_create(0, url) : NULL;
    if (url)
        ROMlib_carbon_cf_release(url);
    if (!bundle)
        return apple_help_saved(call, "AHRegisterHelpBook", apple_help_internal_error);
    char title[256] = {0}, folder[256] = {0}, home[256] = {0};
    const bool metadata = apple_help_book_value(bundle, "CFBundleHelpBookName", title, sizeof title) && *title &&
                          apple_help_book_value(bundle, "CFBundleHelpBookFolder", folder, sizeof folder) &&
                          apple_help_component(folder);
    if (!apple_help_book_value(bundle, "CFAppleHelpAnchor", home, sizeof home) || !apple_help_component(home))
        strcpy(home, "index.html");
    else if (!strrchr(home, '.')) {
        if (strlen(home) + sizeof ".html" > sizeof home) {
            ROMlib_carbon_cf_release(bundle);
            return apple_help_saved(call, "AHRegisterHelpBook", apple_help_internal_error);
        }
        strcat(home, ".html");
    }

    void* root = NULL;
    if (metadata) {
        const uint32_t resources = ROMlib_cfw_BundleCopyResourcesDirectoryURL(US_TO_SYN68K(bundle));
        const uint32_t component = apple_help_cfstring(folder);
        if (resources && component)
            root = ROMlib_carbon_cf_url_append(0, SYN68K_TO_US(resources), SYN68K_TO_US(component), TRUE);
        if (component)
            ROMlib_carbon_cf_release(SYN68K_TO_US(component));
        if (resources)
            ROMlib_carbon_cf_release(SYN68K_TO_US(resources));
    }
    ROMlib_carbon_cf_release(bundle);
    if (!root)
        return apple_help_saved(call, "AHRegisterHelpBook", apple_help_internal_error);

    char* folder_path = apple_help_host_path(call, US_TO_SYN68K(root));
    if (!folder_path) {
        ROMlib_carbon_cf_release(root);
        return apple_help_saved(call, "AHRegisterHelpBook", dirNFErr);
    }
    free(folder_path);
    apple_help_book* book = apple_help_find_book(title);
    if (book) {
        ROMlib_carbon_cf_release(SYN68K_TO_US(book->root));
        book->root = US_TO_SYN68K(root);
        strcpy(book->homepage, home);
        return font_result(call, noErr);
    }
    book = malloc(sizeof *book);
    if (!book) {
        ROMlib_carbon_cf_release(root);
        return font_result(call, memFullErr);
    }
    book->next = apple_help_books;
    book->root = US_TO_SYN68K(root);
    strcpy(book->title, title);
    strcpy(book->homepage, home);
    apple_help_books = book;
    return font_result(call, noErr);
}

static uint32_t apple_help_book_page(const apple_help_book* book, uint32_t path_ref)
{
    char path[4096];
    if (path_ref) {
        void* string = ROMlib_carbon_try_guest_memory(path_ref, 4, 0);
        if (!string || !ROMlib_carbon_cf_string_c(string, path, sizeof path, 0x08000100) ||
            !*path || *path == '/' || strpbrk(path, ":\\\\?#%") || strstr(path, ".."))
            return 0;
    }
    else
        strcpy(path, book->homepage);
    const uint32_t relative = apple_help_cfstring(path);
    if (!relative)
        return 0;
    const uint32_t arguments[] = {0, relative, book->root};
    uint32_t url = 0;
    cfp_call("CFURLCreateWithString", arguments, NELEM(arguments), &url);
    ROMlib_carbon_cf_release(SYN68K_TO_US(relative));
    return url;
}

static uint32_t apple_help_named_page(uint32_t book_ref, uint32_t path_ref)
{
    char name[256];
    void* book_string = ROMlib_carbon_try_guest_memory(book_ref, 4, 0);
    if (!book_string || !ROMlib_carbon_cf_string_c(book_string, name, sizeof name, 0x08000100))
        return 0;
    const apple_help_book* book = apple_help_find_book(name);
    return book ? apple_help_book_page(book, path_ref) : 0;
}

static char* apple_help_host_path(const ROMlib_carbon_ppc_frame* call, uint32_t url)
{
    _Alignas(8) Byte ref[80] = {0};
    _Alignas(8) FSSpec spec = {0};
    uint32_t absolute = 0;
    if (!cfp_call("CFURLCopyAbsoluteURL", &url, 1, &absolute) || !absolute)
        return NULL;
    const uint32_t arguments[] = {absolute, 1};
    uint32_t path_text = 0;
    const bool copied = cfp_call("CFURLCopyFileSystemPath", arguments, NELEM(arguments), &path_text);
    ROMlib_carbon_cf_release(SYN68K_TO_US(absolute));
    if (!copied || !path_text)
        return NULL;
    _Alignas(256) char path_bytes[1024];
    const bool converted = ROMlib_carbon_cf_string_c(SYN68K_TO_US(path_text), path_bytes, sizeof path_bytes, 0);
    ROMlib_carbon_cf_release(SYN68K_TO_US(path_text));
    if (!converted)
        return NULL;
    ROMlib_carbon_ppc_frame catalog = *call;
    catalog.words[0] = US_TO_SYN68K(path_bytes);
    catalog.words[1] = US_TO_SYN68K(ref);
    catalog.words[2] = 0;
    if (!ROMlib_carbon_fs_ref(&catalog, carbon_fs_path_make_ref) || catalog.words[0])
        return NULL;
    catalog.words[0] = US_TO_SYN68K(ref);
    catalog.words[1] = 0;
    catalog.words[2] = 0;
    catalog.words[3] = 0;
    catalog.words[4] = US_TO_SYN68K(&spec);
    catalog.words[5] = 0;
    if (!carbon_fs_FSGetCatalogInfo(&catalog))
        return NULL;
    if (catalog.words[0])
        return NULL;
    char* path = NULL;
    const OSErr status = ROMlib_filename_from_fsspec(&path, &spec);
    if (status) {
        free(path);
        return NULL;
    }
    return path;
}

static bool apple_help_display_url(const ROMlib_carbon_ppc_frame* call, uint32_t url, const char* anchor)
{
    char* path = apple_help_host_path(call, url);
    const bool opened = path && ROMlib_win_open_help_page(path, anchor);
    free(path);
    return opened;
}

static int carbon_AHGotoApplicationHelp(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t bundle_ref = call->words[0];
    void* bundle = bundle_ref ? ROMlib_carbon_try_guest_memory(bundle_ref, 4, 0) : NULL;
    uint32_t object_type = 0, bundle_type = 0;
    if (!bundle || !cfp_call("CFGetTypeID", &bundle_ref, 1, &object_type) ||
        !cfp_call("CFBundleGetTypeID", NULL, 0, &bundle_type) || !bundle_type || object_type != bundle_type)
        return font_result(call, paramErr);

    const uint32_t resources = ROMlib_cfw_BundleCopyResourcesDirectoryURL(bundle_ref);
    char* directory = resources ? apple_help_host_path(call, resources) : NULL;
    if (resources)
        ROMlib_carbon_cf_release(SYN68K_TO_US(resources));
    if (!directory)
        return font_result(call, paramErr);
    free(directory);

    char title[256];
    if (!apple_help_book_value(bundle, "CFBundleHelpBookName", title, sizeof title) || !*title)
        return font_result(call, paramErr);
    const apple_help_book* book = apple_help_find_book(title);
    const uint32_t url = book ? apple_help_book_page(book, 0) : 0;
    if (!url)
        return apple_help_saved(call, "AHGotoApplicationHelp", apple_help_internal_error);
    const bool opened = apple_help_display_url(call, url, NULL);
    ROMlib_carbon_cf_release(SYN68K_TO_US(url));
    return opened ? font_result(call, noErr) : apple_help_saved(call, "AHGotoApplicationHelp", apple_help_internal_error);
}

static int carbon_AHSearch(ROMlib_carbon_ppc_frame* call)
{
    void* query_ref = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], 4, 0) : NULL;
    char query[1024], title[256] = {0};
    if (!query_ref || !ROMlib_carbon_cf_string_c(query_ref, query, sizeof query, 0x08000100) || !*query)
        return font_result(call, paramErr);
    if (call->words[0]) {
        void* book = ROMlib_carbon_try_guest_memory(call->words[0], 4, 0);
        if (!book || !ROMlib_carbon_cf_string_c(book, title, sizeof title, 0x08000100))
            return font_result(call, paramErr);
    }
    if (strstr(query, " AND ") || strstr(query, " OR ") || strstr(query, " NOT "))
        return apple_help_saved(call, "AHSearch", apple_help_internal_error);

    size_t count = 0;
    for (const apple_help_book* book = apple_help_books; book; book = book->next)
        if (!call->words[0] || !strcmp(book->title, title))
            ++count;
    if (!count)
        return apple_help_saved(call, "AHSearch", apple_help_internal_error);
    if (count > UINT_MAX || count > SIZE_MAX / sizeof(char*))
        return font_result(call, memFullErr);
    char** directories = calloc(count, sizeof *directories);
    if (!directories)
        return font_result(call, memFullErr);
    unsigned found = 0;
    for (const apple_help_book* book = apple_help_books; book; book = book->next) {
        if (call->words[0] && strcmp(book->title, title))
            continue;
        char* path = apple_help_host_path(call, book->root);
        if (path)
            directories[found++] = path;
    }
    const int shown = ROMlib_win_search_help((const char* const*)directories, found, query);
    for (unsigned i = 0; i < found; ++i)
        free(directories[i]);
    free(directories);
    return shown ? font_result(call, noErr) : apple_help_saved(call, "AHSearch", apple_help_internal_error);
}

static int carbon_AHLookupAnchor(ROMlib_carbon_ppc_frame* call)
{
    void* anchor_ref = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], 4, 0) : NULL;
    char anchor[1024], title[256] = {0};
    if (!anchor_ref || !ROMlib_carbon_cf_string_c(anchor_ref, anchor, sizeof anchor, 0x08000100) || !*anchor)
        return font_result(call, paramErr);
    if (call->words[0]) {
        void* book = ROMlib_carbon_try_guest_memory(call->words[0], 4, 0);
        if (!book || !ROMlib_carbon_cf_string_c(book, title, sizeof title, 0x08000100))
            return font_result(call, paramErr);
    }
    for (const apple_help_book* book = apple_help_books; book; book = book->next) {
        if (call->words[0] && strcmp(book->title, title))
            continue;
        char* directory = apple_help_host_path(call, book->root);
        const bool found = directory && ROMlib_win_find_help_anchor(directory, anchor);
        free(directory);
        if (found)
            return font_result(call, noErr);
    }
    return apple_help_saved(call, "AHLookupAnchor", apple_help_internal_error);
}

static int carbon_AHGotoMainTOC(ROMlib_carbon_ppc_frame* call)
{
    const uint16_t type = call->words[0];
    if (type > 1)
        return font_result(call, paramErr);
    if (type || !apple_help_books)
        return apple_help_saved(call, "AHGotoMainTOC", apple_help_internal_error);
    size_t count = 0;
    for (const apple_help_book* book = apple_help_books; book; book = book->next)
        ++count;
    if (count > UINT_MAX || count > SIZE_MAX / sizeof(char*))
        return font_result(call, memFullErr);
    const char** titles = calloc(count, sizeof *titles);
    char** filenames = calloc(count, sizeof *filenames);
    if (!titles || !filenames) {
        free(titles);
        free(filenames);
        return font_result(call, memFullErr);
    }
    unsigned pages = 0;
    for (const apple_help_book* book = apple_help_books; book; book = book->next) {
        const uint32_t url = apple_help_book_page(book, 0);
        if (!url)
            continue;
        char* filename = apple_help_host_path(call, url);
        ROMlib_carbon_cf_release(SYN68K_TO_US(url));
        if (filename) {
            titles[pages] = book->title;
            filenames[pages++] = filename;
        }
    }
    const bool opened = pages && ROMlib_win_open_help_index(titles, (const char* const*)filenames, pages);
    for (unsigned i = 0; i < pages; ++i)
        free(filenames[i]);
    free(filenames);
    free(titles);
    return opened ? font_result(call, noErr) : apple_help_saved(call, "AHGotoMainTOC", apple_help_internal_error);
}

static int carbon_AHGotoPage(ROMlib_carbon_ppc_frame* call)
{
    if (!call->words[0] && !call->words[1])
        return font_result(call, paramErr);

    char anchor[1024] = {0};
    if (call->words[2]) {
        void* string = ROMlib_carbon_try_guest_memory(call->words[2], 4, 0);
        if (!string)
            return font_result(call, paramErr);
        if (!ROMlib_carbon_cf_string_c(string, anchor, sizeof anchor, 0x08000100))
            return apple_help_saved(call, "AHGotoPage", apple_help_internal_error);
    }
    uint32_t url = 0;
    if (call->words[0])
        url = apple_help_named_page(call->words[0], call->words[1]);
    else {
        void* path_string = ROMlib_carbon_try_guest_memory(call->words[1], 4, 0);
        if (!path_string)
            return font_result(call, paramErr);
        char location[4096];
        if (ROMlib_carbon_cf_string_c(path_string, location, sizeof location, 0x08000100) &&
            !strncmp(location, "file:/", 6) && (location[6] != '/' || location[7] == '/') &&
            !strchr(location, '#') && !strchr(location, '?')) {
            const uint32_t create[] = {0, call->words[1], 0};
            cfp_call("CFURLCreateWithString", create, NELEM(create), &url);
        }
    }
    if (!url)
        return apple_help_saved(call, "AHGotoPage", apple_help_internal_error);
    const bool opened = apple_help_display_url(call, url, anchor);
    ROMlib_carbon_cf_release(SYN68K_TO_US(url));
    return opened ? font_result(call, noErr) : apple_help_saved(call, "AHGotoPage", apple_help_internal_error);
}

#endif
