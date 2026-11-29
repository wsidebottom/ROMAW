/*+===================================================================
  File:      html_rendering.h

  Summary:   Implements HTML Rendering callback registration and version queries.

  Classes:   None.

  Functions: Private PowerPC frame adapters for CarbonLib exports.

  Origin:    CarbonLib 1.4 and companion HTMLRenderingLib.CL.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_HTML_RENDERING_H
#define ROMAW_CARBON_HTML_RENDERING_H

#include "cf_batch.h"
#include "fs_refs.h"

static int carbon_HRGetHTMLRenderingLibVersion(ROMlib_carbon_ppc_frame* call)
{
    const Byte version[] = {1, 0x0a, 0x80, 0};
    void* output = call->words[0] ? ROMlib_carbon_try_guest_memory(call->words[0], sizeof version, 1) : NULL;
    if (output)
        memcpy(output, version, sizeof version);
    call->words[0] = output ? noErr : paramErr;
    return 1;
}

enum carbon_html_document_field { html_root_url, html_base_url, html_document_url, html_title, html_file };
enum carbon_html_output { html_handle, html_pascal, html_spec, html_cfstring, html_cfurl, html_fsref };

static int carbon_html_result(ROMlib_carbon_ppc_frame* call, int32_t status)
{
    call->words[0] = status;
    return 1;
}

static bool carbon_html_profile(const ROMlib_carbon_reference* reference, uint32_t offset)
{
    return reference->code_offset == offset && reference->code_size == 337592 && reference->toc &&
           reference->toc_offset < reference->toc_size && reference->toc_size - reference->toc_offset > 0x73c4;
}

static int carbon_html_renderer(const ROMlib_carbon_reference* reference, uint32_t renderer, uint32_t* object)
{
    *object = 0;
    if (!renderer || renderer > UINT32_MAX - 4)
        return 1;
    _Alignas(16) uint32_t key = CL(renderer);
    const uint32_t arguments[] = {US_TO_SYN68K(reference->toc) + 0x73c4, US_TO_SYN68K(&key)};
    uint32_t found;
    if (!cfp_private(reference, 0x2ae2c, arguments, NELEM(arguments), &found))
        return 0;
    return !found || cfp_get(renderer + 4, object);
}

static const Byte* carbon_html_c_string(uint32_t address, uint32_t* length)
{
    static const Byte empty[] = {0};
    *length = 0;
    if (!address)
        return empty;
    for (uint32_t i = 0; i <= INT16_MAX && address <= UINT32_MAX - i; ++i) {
        const Byte* byte = ROMlib_carbon_try_guest_memory(address + i, 1, 0);
        if (!byte)
            return NULL;
        if (!*byte) {
            *length = i;
            return ROMlib_carbon_try_guest_memory(address, i + 1, 0);
        }
    }
    return NULL;
}

static int carbon_html_copy_url(ROMlib_carbon_ppc_frame* call, const Byte* text, uint32_t length,
                                enum carbon_html_output format)
{
    if (format == html_handle) {
        Handle handle = ROMlib_carbon_try_guest_memory(call->words[1], sizeof(uint32_t), 1);
        if (!handle)
            return carbon_html_result(call, paramErr);
        Byte* snapshot = malloc(length + 1);
        if (!snapshot)
            return carbon_html_result(call, -5362);
        memcpy(snapshot, text, length + 1);
        SetHandleSize(handle, length + 1);
        const OSErr memory_error = MemError();
        if (memory_error == noErr && STARH(handle))
            memcpy(STARH(handle), snapshot, length + 1);
        free(snapshot);
        return carbon_html_result(call, memory_error == noErr ? noErr : -5362);
    }

    if (!ROMlib_carbon_try_guest_memory(call->words[1], sizeof(uint32_t), 1))
        return carbon_html_result(call, paramErr);
    const Byte empty = 0;
    const uint32_t arguments[] = {0, US_TO_SYN68K(length ? text : &empty), length, 0, 0};
    uint32_t result;
    if (!cfp_call("CFStringCreateWithBytes", arguments, NELEM(arguments), &result))
        return 0;
    if (format == html_cfurl && result) {
        void* string = SYN68K_TO_US(result);
        const void* url = ROMlib_carbon_cf_url_create_string(0, string, NULL);
        ROMlib_carbon_cf_release(string);
        result = url ? US_TO_SYN68K(url) : 0;
    }
    return cfp_write(call->words[1], result) && carbon_html_result(call, noErr);
}

static int carbon_html_document(ROMlib_carbon_ppc_frame* call, const char* name, uint32_t offset,
                                enum carbon_html_document_field field, enum carbon_html_output format)
{
    if (!call->words[1])
        return carbon_html_result(call, paramErr);
    ROMlib_carbon_reference reference;
    if (!ROMlib_carbon_probe_reference("HTMLRenderingLib.CL", name, &reference) || !reference.function)
        return ROMlib_carbon_probe_reference("CarbonLib", name, &reference) && reference.function &&
               ROMlib_carbon_invoke_frame(reference.function, call);
    if (!carbon_html_profile(&reference, offset))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    uint32_t object;
    if (!carbon_html_renderer(&reference, call->words[0], &object))
        return 0;
    if (!object)
        return ROMlib_carbon_invoke_frame(reference.function, call);

    if (field == html_file) {
        if (object > UINT32_MAX - 0xb6)
            return 0;
        const uint32_t address = object + 0xb6;
        const FSSpec* file = ROMlib_carbon_guest_memory(address, sizeof *file, 0);
        if (!file)
            return 0;
        if (format == html_fsref) {
            ROMlib_carbon_ppc_frame convert = {.words = {address, call->words[1]}};
            if (!ROMlib_carbon_fs_ref(&convert, carbon_fs_make_ref_from_spec))
                return 0;
            return carbon_html_result(call, (int16_t)convert.words[0]);
        }
        void* output = ROMlib_carbon_guest_memory(call->words[1], sizeof *file, 1);
        if (!output)
            return 0;
        memmove(output, file, sizeof *file);
        return carbon_html_result(call, noErr);
    }

    if (field == html_title) {
        _Alignas(16) Byte title[256] = {0};
        const uint32_t arguments[] = {object, US_TO_SYN68K(title)};
        if (!cfp_private(&reference, 0x26b4c, arguments, NELEM(arguments), NULL))
            return 0;
        if (format == html_pascal) {
            void* output = ROMlib_carbon_guest_memory(call->words[1], (unsigned)title[0] + 1, 1);
            if (!output)
                return 0;
            memcpy(output, title, (unsigned)title[0] + 1);
            return carbon_html_result(call, noErr);
        }
        if (!ROMlib_carbon_try_guest_memory(call->words[1], sizeof(uint32_t), 1))
            return carbon_html_result(call, paramErr);
        const uint32_t create[] = {0, US_TO_SYN68K(title), 0};
        uint32_t result;
        return cfp_call("CFStringCreateWithPascalString", create, NELEM(create), &result) &&
               cfp_write(call->words[1], result) && carbon_html_result(call, noErr);
    }

    const uint32_t workers[] = {0x29778, 0x2980c, 0x297bc};
    uint32_t text;
    if (!cfp_private(&reference, workers[field], &object, 1, &text))
        return 0;
    uint32_t length;
    const Byte* bytes = carbon_html_c_string(text, &length);
    return bytes ? carbon_html_copy_url(call, bytes, length, format) :
                   ROMlib_carbon_invoke_frame(reference.function, call);
}

#define CARBON_HTML_DOCUMENT_GETTER(suffix, code, field, format)                             \
    static int carbon_HRGet##suffix(ROMlib_carbon_ppc_frame* call)                           \
    {                                                                                        \
        return carbon_html_document(call, "HRGet" #suffix, code, field, format);            \
    }

CARBON_HTML_DOCUMENT_GETTER(RootURL, 0x2d414, html_root_url, html_handle)
CARBON_HTML_DOCUMENT_GETTER(BaseURL, 0x2d594, html_base_url, html_handle)
CARBON_HTML_DOCUMENT_GETTER(HTMLURL, 0x2d714, html_document_url, html_handle)
CARBON_HTML_DOCUMENT_GETTER(Title, 0x2d8b0, html_title, html_pascal)
CARBON_HTML_DOCUMENT_GETTER(HTMLFile, 0x2d998, html_file, html_spec)
CARBON_HTML_DOCUMENT_GETTER(RootURLAsCFString, 0x2e7e4, html_root_url, html_cfstring)
CARBON_HTML_DOCUMENT_GETTER(BaseURLAsCFString, 0x2e898, html_base_url, html_cfstring)
CARBON_HTML_DOCUMENT_GETTER(HTMLURLAsCFURL, 0x2e94c, html_document_url, html_cfurl)
CARBON_HTML_DOCUMENT_GETTER(TitleAsCFString, 0x2ea34, html_title, html_cfstring)
CARBON_HTML_DOCUMENT_GETTER(HTMLFileAsFSRef, 0x2eaa0, html_file, html_fsref)

#undef CARBON_HTML_DOCUMENT_GETTER

enum carbon_html_navigation { html_go_file, html_go_url, html_go_anchor, html_go_data };

static int carbon_html_navigate(ROMlib_carbon_ppc_frame* call, const char* name, uint32_t offset,
                                enum carbon_html_navigation operation)
{
    if (!call->words[1])
        return carbon_html_result(call, paramErr);
    ROMlib_carbon_reference reference;
    if (!ROMlib_carbon_probe_reference("HTMLRenderingLib.CL", name, &reference) || !reference.function)
        return ROMlib_carbon_probe_reference("CarbonLib", name, &reference) && reference.function &&
               ROMlib_carbon_invoke_frame(reference.function, call);
    if (!carbon_html_profile(&reference, offset))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    uint32_t result;
    if (operation == html_go_file) {
        _Alignas(16) FSSpec file;
        ROMlib_carbon_ppc_frame catalog = {.words = {call->words[1], 0, 0, 0, US_TO_SYN68K(&file), 0}};
        if (!ROMlib_carbon_fs_ref(&catalog, carbon_fs_get_catalog))
            return 0;
        if ((int16_t)catalog.words[0] != noErr)
            return carbon_html_result(call, (int16_t)catalog.words[0]);
        const uint32_t arguments[] = {call->words[0], US_TO_SYN68K(&file), call->words[2], call->words[3]};
        return cfp_private(&reference, 0x2cde0, arguments, NELEM(arguments), &result) &&
               carbon_html_result(call, result);
    }

    uint32_t object = call->words[1];
    if (operation == html_go_url) {
        if (!cfp_call("CFURLGetString", &object, 1, &object))
            return 0;
        if (!object)
            return carbon_html_result(call, paramErr);
    }
    const bool data = operation == html_go_data;
    uint32_t length;
    if (!cfp_call(data ? "CFDataGetLength" : "CFStringGetLength", &object, 1, &length))
        return 0;
    if (length >= INT32_MAX)
        return carbon_html_result(call, paramErr);

    Ptr input = NewPtr(length + 1);
    if (!input)
        return carbon_html_result(call, memFullErr);

    bool ready;
    if (data) {
        uint32_t address;
        ready = cfp_call("CFDataGetBytePtr", &object, 1, &address);
        const void* bytes = ready && length ? ROMlib_carbon_try_guest_memory(address, length, 0) : NULL;
        if (bytes)
            memcpy(input, bytes, length);
        else if (length)
            ready = false;
        input[length] = 0;
    }
    else {
        const uint32_t convert[] = {object, US_TO_SYN68K(input), length + 1, 0};
        uint32_t converted;
        ready = cfp_call("CFStringGetCString", convert, NELEM(convert), &converted);
        if (ready && !(uint8_t)converted)
            input[0] = 0;
    }

    int handled = 0;
    if (ready) {
        uint32_t arguments[] = {call->words[0], US_TO_SYN68K(input), call->words[2], call->words[3], 0};
        if (data) {
            arguments[2] = length;
            arguments[3] = call->words[2];
            arguments[4] = call->words[3];
            handled = cfp_private(&reference, 0x2d144, arguments, 5, &result);
        }
        else if (operation == html_go_url)
            handled = cfp_private(&reference, 0x2cf68, arguments, 4, &result);
        else
            handled = cfp_private(&reference, 0x2d2b0, arguments, 2, &result);
    }
    DisposPtr(input);
    return handled && carbon_html_result(call, result);
}

#define CARBON_HTML_NAVIGATION(suffix, code, operation)                                       \
    static int carbon_HRGoTo##suffix(ROMlib_carbon_ppc_frame* call)                            \
    {                                                                                         \
        return carbon_html_navigate(call, "HRGoTo" #suffix, code, operation);                 \
    }

CARBON_HTML_NAVIGATION(FSRef, 0x2e530, html_go_file)
CARBON_HTML_NAVIGATION(CFURL, 0x2e5b8, html_go_url)
CARBON_HTML_NAVIGATION(AnchorCFString, 0x2e684, html_go_anchor)
CARBON_HTML_NAVIGATION(Data, 0x2e724, html_go_data)

#undef CARBON_HTML_NAVIGATION

static int carbon_html_render_flag(ROMlib_carbon_ppc_frame* call, const char* name, uint32_t offset,
                                    uint32_t property)
{
    ROMlib_carbon_reference reference;
    if (!ROMlib_carbon_probe_reference("HTMLRenderingLib.CL", name, &reference) || !reference.function)
        return ROMlib_carbon_probe_reference("CarbonLib", name, &reference) && reference.function &&
               ROMlib_carbon_invoke_frame(reference.function, call);
    if (!carbon_html_profile(&reference, offset))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    uint32_t renderer;
    if (!carbon_html_renderer(&reference, call->words[0], &renderer))
        return 0;
    if (!renderer)
        return carbon_html_result(call, paramErr);

    /* These flags are on the first implementation object in HRReference.
       The two guest workers only store a byte and restore graphics state. */
    uint32_t settings;
    if (!cfp_get(call->words[0], &settings) || !settings || settings > UINT32_MAX - property)
        return 0;
    Byte* flag = ROMlib_carbon_guest_memory(settings + property, sizeof *flag, 1);
    if (!flag)
        return 0;
    *flag = (Byte)call->words[1];
    return carbon_html_result(call, noErr);
}

static int carbon_HRForceQuickdraw(ROMlib_carbon_ppc_frame* call)
{
    return carbon_html_render_flag(call, "HRForceQuickdraw", 0x2c6b4, 0xca);
}

static int carbon_HRSetGrowboxCutout(ROMlib_carbon_ppc_frame* call)
{
    return carbon_html_render_flag(call, "HRSetGrowboxCutout", 0x2cc80, 0xdc);
}

static int carbon_HRGetRenderedImageSize(ROMlib_carbon_ppc_frame* call)
{
    Point* size = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], sizeof *size, 1) : NULL;
    if (!size)
        return carbon_html_result(call, paramErr);

    ROMlib_carbon_reference reference;
    if (!ROMlib_carbon_probe_reference("HTMLRenderingLib.CL", "HRGetRenderedImageSize", &reference) ||
        !reference.function)
        return ROMlib_carbon_probe_reference("CarbonLib", "HRGetRenderedImageSize", &reference) &&
               reference.function && ROMlib_carbon_invoke_frame(reference.function, call);
    if (!carbon_html_profile(&reference, 0x2c3c4))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    _Alignas(16) uint32_t width = 0, height = 0;
    const uint32_t arguments[] = {call->words[0], US_TO_SYN68K(&width), US_TO_SYN68K(&height)};
    uint32_t status;
    if (!cfp_private(&reference, 0x2e220, arguments, NELEM(arguments), &status))
        return 0;
    if (!status) {
        const Point dimensions = {CW((uint16_t)CL(height)), CW((uint16_t)CL(width))};
        memcpy(size, &dimensions, sizeof dimensions);
    }
    return carbon_html_result(call, status);
}

static int carbon_HRSetDrawBorder(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    if (!ROMlib_carbon_probe_reference("HTMLRenderingLib.CL", "HRSetDrawBorder", &reference) || !reference.function)
        return ROMlib_carbon_probe_reference("CarbonLib", "HRSetDrawBorder", &reference) && reference.function &&
               ROMlib_carbon_invoke_frame(reference.function, call);
    if (!carbon_html_profile(&reference, 0x2ca7c))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    uint32_t renderer;
    if (!carbon_html_renderer(&reference, call->words[0], &renderer))
        return 0;
    if (!renderer)
        return carbon_html_result(call, paramErr);

    uint32_t settings, owner;
    if (!cfp_get(call->words[0], &settings) || !settings || settings > UINT32_MAX - 0xd8 ||
        !cfp_get(settings + 0xd8, &owner))
        return 0;
    /* On the embedded path the companion only records the border byte. */
    if (!owner)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    Byte* border = ROMlib_carbon_guest_memory(settings + 0xd0, 1, 1);
    if (!border)
        return 0;
    *border = (Byte)call->words[1];
    return carbon_html_result(call, noErr);
}

static int carbon_HRScrollToLocation(ROMlib_carbon_ppc_frame* call)
{
    const Point* position = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], sizeof *position, 0) : NULL;
    if (!position)
        return carbon_html_result(call, paramErr);

    ROMlib_carbon_reference reference;
    if (!ROMlib_carbon_probe_reference("HTMLRenderingLib.CL", "HRScrollToLocation", &reference) ||
        !reference.function)
        return ROMlib_carbon_probe_reference("CarbonLib", "HRScrollToLocation", &reference) && reference.function &&
               ROMlib_carbon_invoke_frame(reference.function, call);
    if (!carbon_html_profile(&reference, 0x2c548))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    const uint32_t arguments[] = {call->words[0], (int32_t)(int16_t)CW(position->h),
                                  (int32_t)(int16_t)CW(position->v)};
    uint32_t status;
    return cfp_private(&reference, 0x2e3b8, arguments, NELEM(arguments), &status) && carbon_html_result(call, status);
}

static int carbon_html_window_operation(ROMlib_carbon_ppc_frame* call, const char* name, uint32_t offset,
                                         uint32_t worker, unsigned count)
{
    if (!call->words[0])
        return carbon_html_result(call, paramErr);
    ROMlib_carbon_reference reference;
    if (!ROMlib_carbon_probe_reference("HTMLRenderingLib.CL", name, &reference) || !reference.function)
        return ROMlib_carbon_probe_reference("CarbonLib", name, &reference) && reference.function &&
               ROMlib_carbon_invoke_frame(reference.function, call);
    if (!carbon_html_profile(&reference, offset))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    uint32_t status;
    return cfp_private(&reference, worker, call->words, count, &status) && carbon_html_result(call, status);
}

static int carbon_HRNewReferenceInWindow(ROMlib_carbon_ppc_frame* call)
{
    if (!call->words[0] || !ROMlib_carbon_try_guest_memory(call->words[0], sizeof(uint32_t), 1))
        return carbon_html_result(call, paramErr);
    return carbon_html_window_operation(call, "HRNewReferenceInWindow", 0x2e144, 0x2a4c4, 3);
}

static int carbon_HRSetWindowRef(ROMlib_carbon_ppc_frame* call)
{
    return carbon_html_window_operation(call, "HRSetWindowRef", 0x2e164, 0x2bbe0, 2);
}

static int carbon_HRDrawInPort(ROMlib_carbon_ppc_frame* call)
{
    if (!call->words[2])
        return carbon_html_result(call, paramErr);
    ROMlib_carbon_reference reference;
    if (!ROMlib_carbon_probe_reference("HTMLRenderingLib.CL", "HRDrawInPort", &reference) || !reference.function)
        return ROMlib_carbon_probe_reference("CarbonLib", "HRDrawInPort", &reference) && reference.function &&
               ROMlib_carbon_invoke_frame(reference.function, call);
    if (!carbon_html_profile(&reference, 0x2e18c))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    _Alignas(16) uint32_t saved_port;
    const uint32_t save[] = {US_TO_SYN68K(&saved_port), UINT32_MAX};
    if (!cfp_private(&reference, 0x3bcf4, save, 1, NULL))
        return 0;
    const uint32_t port[] = {call->words[0], call->words[2]};
    uint32_t status;
    int handled = cfp_private(&reference, 0x2bbe0, port, NELEM(port), &status);
    if (handled && !status)
        handled = cfp_private(&reference, 0x2c038, call->words, 2, &status);
    const int restored = cfp_private(&reference, 0x3bd74, save, NELEM(save), NULL);
    return handled && restored && carbon_html_result(call, status);
}

static int carbon_HRSetScrollbarState(ROMlib_carbon_ppc_frame* call)
{
    const int16_t horizontal = (int16_t)call->words[1], vertical = (int16_t)call->words[2];
    if (horizontal < 0 || horizontal > 2 || vertical < 0 || vertical > 2)
        return carbon_html_result(call, paramErr);

    ROMlib_carbon_reference reference;
    if (!ROMlib_carbon_probe_reference("HTMLRenderingLib.CL", "HRSetScrollbarState", &reference) || !reference.function)
        return ROMlib_carbon_probe_reference("CarbonLib", "HRSetScrollbarState", &reference) && reference.function &&
               ROMlib_carbon_invoke_frame(reference.function, call);
    if (!carbon_html_profile(&reference, 0x2c814))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    uint32_t renderer;
    if (!carbon_html_renderer(&reference, call->words[0], &renderer))
        return 0;
    if (!renderer)
        return carbon_html_result(call, paramErr);
    uint32_t settings, drawing, vtable, get_port;
    if (!cfp_get(call->words[0], &settings) || !settings || call->words[0] > UINT32_MAX - 8 ||
        !cfp_get(call->words[0] + 8, &drawing) || !drawing || drawing > UINT32_MAX - 4 ||
        !cfp_get(drawing + 4, &vtable) || !vtable || vtable > UINT32_MAX - 0x18 ||
        !cfp_get(vtable + 0x18, &get_port) || !get_port)
        return ROMlib_carbon_invoke_frame(reference.function, call);

    uint32_t port;
    if (!cfp_callback(get_port, &drawing, 1, &port))
        return 0;
    CGrafPtr target = port ? ROMlib_carbon_try_guest_memory(port, sizeof(CGrafPort), 0) : NULL;
    if (!target)
        return ROMlib_carbon_invoke_frame(reference.function, call);

    HIDDEN_GrafPtr old_port;
    GetPort(&old_port);
    SetPort((GrafPtr)target);
    const uint32_t zero = 0;
    _Alignas(16) Byte context[96];
    const uint32_t scope[] = {US_TO_SYN68K(context), port};
    const int prepared = cfp_private(&reference, 0x36f50, &zero, 1, NULL) &&
                         cfp_private(&reference, 0x3c4d0, scope, NELEM(scope), NULL);
    int updated = 0, restored = 0;
    if (prepared) {
        const uint32_t states = ((uint32_t)horizontal << 16) | (uint16_t)vertical;
        const uint32_t update[] = {settings, states};
        updated = cfp_private(&reference, 0x469b0, update, NELEM(update), NULL);
        const uint32_t finish[] = {scope[0], UINT32_MAX};
        restored = cfp_private(&reference, 0x3c520, finish, NELEM(finish), NULL);
    }
    SetPort(HIDDEN_NATIVE(old_port));
    return updated && restored && carbon_html_result(call, noErr);
}

static int carbon_html_change_callback(ROMlib_carbon_ppc_frame* call, const char* name, uint32_t offset,
                                       uint32_t property, bool install)
{
    const uint32_t renderer = call->words[install ? 1 : 0];
    if (!renderer)
        return 1;

    ROMlib_carbon_reference reference;
    if (!ROMlib_carbon_probe_reference("HTMLRenderingLib.CL", name, &reference))
        return ROMlib_carbon_probe_reference("CarbonLib", name, &reference) &&
               ROMlib_carbon_invoke_frame(reference.function, call);
    if (!carbon_html_profile(&reference, offset))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    uint32_t object;
    if (!carbon_html_renderer(&reference, renderer, &object))
        return 0;
    if (!object)
        return 1;
    if (object > UINT32_MAX - property)
        return 0;
    const uint32_t pair[] = {install ? CL(call->words[2]) : 0, install ? CL(call->words[0]) : 0};
    void* storage = ROMlib_carbon_guest_memory(object + property, sizeof pair, 1);
    if (!storage)
        return 0;
    memcpy(storage, pair, sizeof pair);
    return 1;
}

#define CARBON_HTML_CALLBACKS(suffix, field, register_code, unregister_code)                                  \
    static int carbon_HRRegister##suffix##UPP(ROMlib_carbon_ppc_frame* call)                                   \
    {                                                                                                         \
        return carbon_html_change_callback(call, "HRRegister" #suffix "UPP", register_code, field, true);     \
    }                                                                                                         \
    static int carbon_HRUnregister##suffix##UPP(ROMlib_carbon_ppc_frame* call)                                 \
    {                                                                                                         \
        return carbon_html_change_callback(call, "HRUnregister" #suffix "UPP", unregister_code, field, false); \
    }

CARBON_HTML_CALLBACKS(URLToFSSpec, 0x1c8, 0x2ddfc, 0x2de98)
CARBON_HTML_CALLBACKS(WasURLVisited, 0x1d0, 0x2df14, 0x2dfb0)
CARBON_HTML_CALLBACKS(NewURL, 0x1d8, 0x2e02c, 0x2e0c8)
CARBON_HTML_CALLBACKS(URLToFSRef, 0x1e0, 0x2f0f8, 0x2f194)
CARBON_HTML_CALLBACKS(NewCFURL, 0x1e8, 0x2efe0, 0x2f07c)
CARBON_HTML_CALLBACKS(WasCFURLVisited, 0x1f0, 0x2eec8, 0x2ef64)

#undef CARBON_HTML_CALLBACKS

#endif
