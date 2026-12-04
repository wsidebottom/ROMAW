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

static int carbon_HRSetEmbeddingControl(ROMlib_carbon_ppc_frame* call)
{
    static const char name[] = "HRSetEmbeddingControl";
    static const uint32_t stock_wrapper[] = {
        0x7c0802a6, 0x93a1fff4, 0x93c1fff8, 0x93e1fffc, 0x90010008, 0x9421ffb0,
        0x39827ea8, 0x7c9f2378, 0x88ac0000, 0x7c7e1b78, 0x83a2ee3c, 0x2c050000,
        0x40820008, 0x4bffead1, 0x801d0000, 0x2c000000, 0x40820024, 0x3860fffc,
        0x38210050, 0x80010008, 0x7c0803a6, 0x83a1fff4, 0x83c1fff8, 0x83e1fffc,
        0x4e800020, 0x819d0000, 0x7fc3f378, 0x7fe4fb78, 0x4808c1b5,
    };
    static const uint32_t stock_companion[] = {0x3860ffce, 0x4e800020};
    ROMlib_carbon_reference wrapper, companion;
    const bool have_wrapper = ROMlib_carbon_probe_reference("CarbonLib", name, &wrapper);

    if (have_wrapper) {
        uint32_t slot, target;
        const Byte* initialized = NULL;
        if (wrapper.toc && wrapper.toc_size > 0x7ea8) {
            initialized = ROMlib_carbon_try_guest_memory(US_TO_SYN68K(wrapper.toc) + 0x7ea8, 1, 0);
        }
        if (!initialized || !*initialized || wrapper.code_offset != 0x2cd7c ||
            !carbon_reference_code_matches(&wrapper, 0x2cd7c, stock_wrapper, NELEM(stock_wrapper)) ||
            !wrapper.toc || wrapper.toc_offset < 0x11c4 ||
            !cfp_get(US_TO_SYN68K(wrapper.toc) - 0x11c4, &slot) || !slot || !cfp_get(slot, &target) ||
            !target || !ROMlib_carbon_probe_reference("HTMLRenderingLib.CL", name, &companion) ||
            target != US_TO_SYN68K(companion.function) ||
            !carbon_reference_code_matches(&companion, 0x2e184, stock_companion, NELEM(stock_companion))) {
            /* The wrapper owns lazy initialization and any alternate dispatch target. */
            return ROMlib_carbon_load_reference("CarbonLib", name, &wrapper) &&
                   ROMlib_carbon_invoke_frame(wrapper.function, call);
        }
        return carbon_html_result(call, paramErr);
    }

    if (ROMlib_carbon_load_reference("HTMLRenderingLib.CL", name, &companion)) {
        if (companion.code_offset == 0x2e184 &&
            carbon_reference_code_matches(&companion, 0x2e184, stock_companion, NELEM(stock_companion)))
            return carbon_html_result(call, paramErr);
        return ROMlib_carbon_invoke_frame(companion.function, call);
    }
    return carbon_html_result(call, -4);
}

static bool carbon_html_profile(const ROMlib_carbon_reference* reference, uint32_t offset)
{
    /* The loader reports the available extent starting at the TOC, so the
       offsets in this profile are relative to that extent. */
    return reference->code_offset == offset && reference->code_size == 337592 && reference->toc &&
           reference->toc_offset == 0x8000 && reference->toc_size == 0x7b9e;
}

static int carbon_html_lookup(const ROMlib_carbon_reference* ref, uint32_t handle, uint32_t* entry)
{
    *entry = 0;
    if (!handle || handle > UINT32_MAX - 8)
        return 1;
    _Alignas(16) uint32_t key = CL(handle);
    const uint32_t args[] = {US_TO_SYN68K(ref->toc) + 0x73c4, US_TO_SYN68K(&key)};
    return cfp_private(ref, 0x2ae2c, args, NELEM(args), entry);
}

static int carbon_html_renderer(const ROMlib_carbon_reference* ref, uint32_t handle, uint32_t* object)
{
    uint32_t entry;
    *object = 0;
    return carbon_html_lookup(ref, handle, &entry) && (!entry || cfp_get(handle + 4, object));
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

static int carbon_HRScreenConfigurationChanged(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    if (!ROMlib_carbon_probe_reference("HTMLRenderingLib.CL", "HRScreenConfigurationChanged", &ref) || !ref.function)
        return ROMlib_carbon_probe_reference("CarbonLib", "HRScreenConfigurationChanged", &ref) && ref.function &&
               ROMlib_carbon_invoke_frame(ref.function, call);
    if (!carbon_html_profile(&ref, 0x2ae84))
        return ROMlib_carbon_invoke_frame(ref.function, call);

    _Alignas(16) Byte graphics_state[0x4c] = {0}, iterator[16] = {0};
    _Alignas(8) uint32_t current = 0;
    uint32_t port;
    if (!cfp_private(&ref, 0x3bcc8, NULL, 0, &port))
        return 0;
    const uint32_t state[] = {US_TO_SYN68K(graphics_state), port};
    if (!cfp_private(&ref, 0x3c4d0, state, NELEM(state), NULL))
        return 0;
    const uint32_t traversal[] = {US_TO_SYN68K(iterator), US_TO_SYN68K(ref.toc) + 0x73c4, 0};
    const uint32_t next[] = {traversal[0], US_TO_SYN68K(&current)};
    const int acquired = cfp_private(&ref, 0x2afbc, traversal, NELEM(traversal), NULL);
    int ok = acquired;
    while (ok) {
        uint32_t has_entry, renderer;
        ok = cfp_private(&ref, 0x2af38, next, NELEM(next), &has_entry);
        if (!ok || !(uint8_t)has_entry)
            break;
        const uint32_t entry = CL(current);
        ok = entry && cfp_get(entry + 4, &renderer) && renderer &&
             cfp_private(&ref, 0x26bfc, &renderer, 1, NULL);
    }
    const uint32_t finish[] = {traversal[0], UINT32_MAX};
    const uint32_t restore[] = {state[0], UINT32_MAX};
    const int released = !acquired || cfp_private(&ref, 0x2af5c, finish, NELEM(finish), NULL);
    const int restored = cfp_private(&ref, 0x3c520, restore, NELEM(restore), NULL);
    return ok && released && restored;
}

static int carbon_HRFreeMemory(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    if (!ROMlib_carbon_probe_reference("HTMLRenderingLib.CL", "HRFreeMemory", &ref) || !ref.function)
        return ROMlib_carbon_probe_reference("CarbonLib", "HRFreeMemory", &ref) && ref.function &&
               ROMlib_carbon_invoke_frame(ref.function, call);
    if (!carbon_html_profile(&ref, 0x2ae54))
        return ROMlib_carbon_invoke_frame(ref.function, call);

    _Alignas(8) uint32_t remaining = CL(call->words[0]);
    const uint32_t args[] = {1, US_TO_SYN68K(&remaining)};
    return cfp_private(&ref, 0x2a190, args, NELEM(args), NULL) && carbon_html_result(call, CL(remaining));
}

static int carbon_html_method(uint32_t object, uint32_t offset, const uint32_t* arguments, unsigned count,
                              uint32_t* result)
{
    uint32_t table, method;
    return cfp_get(object + 4, &table) && table && cfp_get(table + offset, &method) && method &&
           cfp_callback(method, arguments, count, result);
}

static int carbon_html_configure_port(ROMlib_carbon_ppc_frame* call, bool rectangle)
{
    const char* name = rectangle ? "HRSetRenderingRect" : "HRSetGrafPtr";
    ROMlib_carbon_reference ref;
    if (!ROMlib_carbon_probe_reference("HTMLRenderingLib.CL", name, &ref) || !ref.function)
        return ROMlib_carbon_probe_reference("CarbonLib", name, &ref) && ref.function &&
               ROMlib_carbon_invoke_frame(ref.function, call);
    if (!carbon_html_profile(&ref, rectangle ? 0x2c22c : 0x2bbe0))
        return ROMlib_carbon_invoke_frame(ref.function, call);

    const uint32_t handle = call->words[0], input = call->words[1];
    uint32_t renderer, graphics, settings, port = input;
    const Rect* bounds = rectangle && input ? ROMlib_carbon_try_guest_memory(input, sizeof(Rect), 0) : NULL;
    if (!carbon_html_renderer(&ref, handle, &renderer))
        return 0;
    if (!renderer || !input || (rectangle && !bounds))
        return carbon_html_result(call, paramErr);
    if (!cfp_get(handle + 8, &graphics) || !graphics)
        return 0;

    Rect size = {0};
    if (rectangle) {
        if (!cfp_get(handle, &settings) || !settings || !carbon_html_method(graphics, 0x18, &graphics, 1, &port))
            return 0;
        memcpy(&size, bounds, sizeof size);
    }

    _Alignas(16) uint32_t saved_port = 0;
    _Alignas(16) Byte graphics_state[0x4c] = {0};
    const uint32_t save[] = {US_TO_SYN68K(&saved_port), UINT32_MAX};
    const uint32_t state[] = {US_TO_SYN68K(graphics_state), port};
    const uint32_t reset = 0;
    if (!cfp_private(&ref, 0x3bcf4, save, 1, NULL))
        return 0;
    int ok = !rectangle || (cfp_private(&ref, 0x4d768, &port, 1, NULL) &&
                            cfp_private(&ref, 0x36f50, &reset, 1, NULL));
    const int have_state = ok && cfp_private(&ref, 0x3c4d0, state, NELEM(state), NULL);
    ok = have_state && (rectangle || cfp_private(&ref, 0x36f50, &reset, 1, NULL));
    if (ok && rectangle) {
        const int32_t left = (int16_t)CW(size.left), top = (int16_t)CW(size.top);
        const uint32_t move[] = {settings, left, top, 0};
        const uint32_t resize[] = {settings, (int16_t)CW(size.right) - left, (int16_t)CW(size.bottom) - top, 0};
        ok = cfp_private(&ref, 0x39dc0, move, NELEM(move), NULL) &&
             cfp_private(&ref, 0x39a84, resize, NELEM(resize), NULL);
    }
    else if (ok) {
        const uint32_t args[] = {graphics, port};
        ok = cfp_private(&ref, 0x47270, args, NELEM(args), NULL);
    }
    const uint32_t restore[] = {state[0], UINT32_MAX};
    const int restored_state = !have_state || cfp_private(&ref, 0x3c520, restore, NELEM(restore), NULL);
    const int restored_port = cfp_private(&ref, 0x3bd74, save, NELEM(save), NULL);
    return ok && restored_state && restored_port && carbon_html_result(call, noErr);
}

static int carbon_HRSetGrafPtr(ROMlib_carbon_ppc_frame* call)
{
    return carbon_html_configure_port(call, false);
}

static int carbon_HRSetRenderingRect(ROMlib_carbon_ppc_frame* call)
{
    return carbon_html_configure_port(call, true);
}

static int carbon_HRGetRenderedImageSize32(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    if (!ROMlib_carbon_probe_reference("HTMLRenderingLib.CL", "HRGetRenderedImageSize32", &ref) || !ref.function)
        return ROMlib_carbon_probe_reference("CarbonLib", "HRGetRenderedImageSize32", &ref) && ref.function &&
               ROMlib_carbon_invoke_frame(ref.function, call);
    if (!carbon_html_profile(&ref, 0x2e220))
        return ROMlib_carbon_invoke_frame(ref.function, call);

    const uint32_t width = call->words[1], height = call->words[2];
    const uint32_t handle = call->words[0];
    uint32_t renderer, graphics, table, method, port;
    if (!carbon_html_renderer(&ref, handle, &renderer))
        return 0;
    if (!renderer || (width && !ROMlib_carbon_try_guest_memory(width, 4, 1)) ||
        (height && !ROMlib_carbon_try_guest_memory(height, 4, 1)))
        return carbon_html_result(call, paramErr);
    if (!cfp_get(handle + 8, &graphics) || !graphics || !cfp_get(graphics + 4, &table) || !table ||
        !cfp_get(table + 0x18, &method) || !method || !cfp_callback(method, &graphics, 1, &port) ||
        !cfp_get(renderer + 4, &table) || !table || !cfp_get(table + 0x170, &method) || !method)
        return 0;

    _Alignas(16) uint32_t saved_port = 0, dimensions[2] = {0};
    _Alignas(16) Byte graphics_state[0x4c] = {0};
    const uint32_t save[] = {US_TO_SYN68K(&saved_port), UINT32_MAX};
    const uint32_t state[] = {US_TO_SYN68K(graphics_state), port};
    const uint32_t reset = 0;
    if (!cfp_private(&ref, 0x3bcf4, save, 1, NULL))
        return 0;
    int ok = cfp_private(&ref, 0x4d768, &port, 1, NULL) && cfp_private(&ref, 0x36f50, &reset, 1, NULL);
    const int have_state = ok && cfp_private(&ref, 0x3c4d0, state, NELEM(state), NULL);
    if (have_state) {
        const uint32_t measure[] = {renderer, US_TO_SYN68K(dimensions)};
        ok = cfp_callback(method, measure, NELEM(measure), NULL);
        const uint32_t restore[] = {state[0], UINT32_MAX};
        const int restored = cfp_private(&ref, 0x3c520, restore, NELEM(restore), NULL);
        ok = ok && restored;
    }
    const int restored = cfp_private(&ref, 0x3bd74, save, NELEM(save), NULL);
    return have_state && ok && restored && (!height || cfp_write(height, CL(dimensions[0]))) &&
           (!width || cfp_write(width, CL(dimensions[1]))) && carbon_html_result(call, noErr);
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

static int carbon_HRNewReference(ROMlib_carbon_ppc_frame* call)
{
    if (!call->words[2] || !call->words[0] || !ROMlib_carbon_try_guest_memory(call->words[0], sizeof(uint32_t), 1))
        return carbon_html_result(call, paramErr);
    return carbon_html_window_operation(call, "HRNewReference", 0x2a4c4, 0x2a4c4, 3);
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

enum carbon_html_display_operation { html_activate, html_deactivate, html_scroll, html_dispose, html_anchor, html_file_path, html_url_path, html_buffer };

static int carbon_html_display(ROMlib_carbon_ppc_frame* call, enum carbon_html_display_operation operation)
{
    static const char* const names[] = {"HRActivate", "HRDeactivate", "HRScrollToImageLocation32", "HRDisposeReference", "HRGoToAnchor",
                                        "HRGoToFile", "HRGoToURL", "HRGoToPtr"};
    static const uint32_t offsets[] = {0x2bd08, 0x2bea0, 0x2e3b8, 0x2ac98, 0x2d2b0, 0x2cde0, 0x2cf68, 0x2d144};
    const char* name = names[operation];
    const bool use_theme = operation == html_activate || operation == html_deactivate;
    const bool url_navigation = operation == html_url_path;
    ROMlib_carbon_reference ref;
    if (!ROMlib_carbon_probe_reference("HTMLRenderingLib.CL", name, &ref) || !ref.function)
        return ROMlib_carbon_probe_reference("CarbonLib", name, &ref) && ref.function &&
               ROMlib_carbon_invoke_frame(ref.function, call);
    if (!carbon_html_profile(&ref, offsets[operation]))
        return ROMlib_carbon_invoke_frame(ref.function, call);

    const uint32_t handle = call->words[0];
    uint32_t entry, renderer, graphics, port;
    if (!carbon_html_lookup(&ref, handle, &entry))
        return 0;
    if (!entry)
        return carbon_html_result(call, paramErr);
    if (!cfp_get(handle + 4, &renderer))
        return 0;
    if (!cfp_get(handle + 8, &graphics) || !graphics || !carbon_html_method(graphics, 0x18, &graphics, 1, &port))
        return 0;

    _Alignas(16) uint32_t saved_port = 0, work_port = 0, theme_state = 0;
    _Alignas(16) Byte graphics_state[0x4c] = {0};
    const uint32_t saved[] = {US_TO_SYN68K(&saved_port), UINT32_MAX};
    const uint32_t working[] = {US_TO_SYN68K(&work_port), UINT32_MAX};
    const uint32_t state[] = {US_TO_SYN68K(graphics_state), port};
    const uint32_t theme[] = {US_TO_SYN68K(&theme_state), UINT32_MAX};
    const uint32_t default_theme[] = {theme[0], UINT32_MAX - 1};
    const uint32_t reset = 0;
    if (!cfp_private(&ref, 0x3bcf4, saved, 1, NULL))
        return 0;
    int have_theme = use_theme && cfp_private(&ref, 0x4a1e0, theme, 1, NULL);
    int ok = (!use_theme || (have_theme && cfp_private(&ref, 0x4a274, default_theme, NELEM(default_theme), NULL) &&
                          cfp_private(&ref, 0x4a354, theme, NELEM(theme), NULL))) &&
             cfp_private(&ref, 0x4d768, &port, 1, NULL) && cfp_private(&ref, 0x36f50, &reset, 1, NULL);
    const int have_state = ok && cfp_private(&ref, 0x3c4d0, state, NELEM(state), NULL);
    const int have_working = have_state && cfp_private(&ref, 0x3bcf4, working, 1, NULL);
    const uint32_t position[] = {renderer, call->words[1], call->words[2], 0};
    ok = have_working;
    if (ok && url_navigation) {
        have_theme = cfp_private(&ref, 0x4a1e0, theme, 1, NULL);
        ok = have_theme && cfp_private(&ref, 0x4a274, default_theme, NELEM(default_theme), NULL) &&
             cfp_private(&ref, 0x4a354, theme, NELEM(theme), NULL);
    }
    uint32_t status = noErr;
    if (!ok)
        ok = 0;
    else if (operation == html_dispose) {
        const uint32_t delete_object[] = {graphics, 1};
        const uint32_t erase_entry[] = {US_TO_SYN68K(ref.toc) + 0x73c4, 1, entry};
        ok = carbon_html_method(graphics, 8, delete_object, NELEM(delete_object), NULL) &&
             cfp_private(&ref, 0x2fc24, erase_entry, NELEM(erase_entry), NULL);
    }
    else if (operation == html_file_path) {
        const uint32_t args[] = {renderer, call->words[1], (uint8_t)call->words[2] != 0, (uint8_t)call->words[3] != 0};
        ok = renderer && cfp_private(&ref, 0x266dc, args, NELEM(args), &status);
    }
    else if (url_navigation) {
        const uint32_t url = call->words[1];
        uint32_t length;
        if (renderer && cfp_private(&ref, 0x4b42c, &url, 1, &length)) {
            const uint32_t args[] = {renderer, url, length, (uint8_t)call->words[2] != 0, 0, 0,
                                     (uint8_t)call->words[3] != 0};
            ok = cfp_private(&ref, 0x26794, args, NELEM(args), &status);
        }
        else
            ok = 0;
    }
    else if (operation == html_buffer) {
        const uint32_t args[] = {renderer, call->words[1], call->words[2], call->words[3], call->words[4]};
        ok = renderer && cfp_private(&ref, 0x2655c, args, NELEM(args), &status);
    }
    else if (operation == html_scroll)
        ok = renderer && cfp_private(&ref, 0x3798c, position, NELEM(position), NULL);
    else if (operation == html_anchor)
        ok = renderer && cfp_private(&ref, 0x26b74, position, 2, NULL);
    else
        ok = carbon_html_method(graphics, operation == html_activate ? 0xb4 : 0xb8, &graphics, 1, NULL);

    const uint32_t restore_state[] = {state[0], UINT32_MAX};
    const int restored_url_theme = !url_navigation || !have_theme ||
                                   cfp_private(&ref, 0x4a214, theme, NELEM(theme), NULL);
    const int restored_working = !have_working || cfp_private(&ref, 0x3bd74, working, NELEM(working), NULL);
    const int restored_state = !have_state || cfp_private(&ref, 0x3c520, restore_state, NELEM(restore_state), NULL);
    const int restored_theme = url_navigation || !have_theme || cfp_private(&ref, 0x4a214, theme, NELEM(theme), NULL);
    const int restored_port = cfp_private(&ref, 0x3bd74, saved, NELEM(saved), NULL);
    return ok && restored_url_theme && restored_working && restored_state && restored_theme && restored_port &&
           carbon_html_result(call, (int16_t)status);
}

static int carbon_HRActivate(ROMlib_carbon_ppc_frame* call)
{
    return carbon_html_display(call, html_activate);
}

static int carbon_HRDeactivate(ROMlib_carbon_ppc_frame* call)
{
    return carbon_html_display(call, html_deactivate);
}

static int carbon_HRScrollToImageLocation32(ROMlib_carbon_ppc_frame* call)
{
    return carbon_html_display(call, html_scroll);
}

static int carbon_HRDisposeReference(ROMlib_carbon_ppc_frame* call)
{
    return carbon_html_display(call, html_dispose);
}

static int carbon_HRGoToAnchor(ROMlib_carbon_ppc_frame* call)
{
    return carbon_html_display(call, html_anchor);
}

static int carbon_HRGoToFile(ROMlib_carbon_ppc_frame* call)
{
    return carbon_html_display(call, html_file_path);
}

static int carbon_HRGoToURL(ROMlib_carbon_ppc_frame* call)
{
    return carbon_html_display(call, html_url_path);
}

static int carbon_HRGoToPtr(ROMlib_carbon_ppc_frame* call)
{
    return carbon_html_display(call, html_buffer);
}

static int html_event_to_renderer(const ROMlib_carbon_reference* ref, uint32_t handle, uint32_t event,
                                  bool idle, uint32_t* handled)
{
    uint32_t graphics, renderer, port;
    if (!cfp_get(handle + 8, &graphics) || !graphics || !cfp_get(handle + 4, &renderer) || !renderer ||
        !carbon_html_method(graphics, 0x18, &graphics, 1, &port))
        return 0;

    _Alignas(16) Byte graphics_state[0x4c] = {0};
    _Alignas(16) uint32_t work_port = 0, theme_state = 0;
    const uint32_t state[] = {US_TO_SYN68K(graphics_state), port};
    const uint32_t working[] = {US_TO_SYN68K(&work_port), UINT32_MAX};
    const uint32_t theme[] = {US_TO_SYN68K(&theme_state), UINT32_MAX};
    const uint32_t default_theme[] = {theme[0], UINT32_MAX - 1};
    const uint32_t reset = 0;

    int ok = cfp_private(ref, 0x4d768, &port, 1, NULL) &&
             (idle || cfp_private(ref, 0x36f50, &reset, 1, NULL));
    const int have_state = ok && cfp_private(ref, 0x3c4d0, state, NELEM(state), NULL);
    const int have_working = have_state && cfp_private(ref, 0x3bcf4, working, 1, NULL);
    const int have_theme = have_working && !idle && cfp_private(ref, 0x4a1e0, theme, 1, NULL);
    const uint32_t args[] = {renderer, event};
    if (!have_working)
        ok = 0;
    else if (idle)
        ok = cfp_private(ref, 0x36f50, &reset, 1, NULL) &&
             carbon_html_method(renderer, 0x1f8, args, NELEM(args), NULL);
    else
        ok = have_theme && cfp_private(ref, 0x4a274, default_theme, NELEM(default_theme), NULL) &&
             cfp_private(ref, 0x4a354, theme, NELEM(theme), NULL) &&
             cfp_private(ref, 0x28364, args, NELEM(args), handled);

    const uint32_t restore_state[] = {state[0], UINT32_MAX};
    const int restored_theme = !have_theme || cfp_private(ref, 0x4a214, theme, NELEM(theme), NULL);
    const int restored_port = !have_working || cfp_private(ref, 0x3bd74, working, NELEM(working), NULL);
    const int restored_state = !have_state || cfp_private(ref, 0x3c520, restore_state, NELEM(restore_state), NULL);
    return ok && restored_theme && restored_port && restored_state;
}

static int html_event_visit_renderers(const ROMlib_carbon_reference* ref, uint32_t event, bool idle, uint32_t* handled)
{
    _Alignas(16) Byte iterator[16] = {0};
    _Alignas(8) uint32_t current = 0;
    const uint32_t traversal[] = {US_TO_SYN68K(iterator), US_TO_SYN68K(ref->toc) + 0x73c4, 0};
    const uint32_t next[] = {traversal[0], US_TO_SYN68K(&current)};
    if (!cfp_private(ref, 0x2afbc, traversal, NELEM(traversal), NULL))
        return 0;

    int ok = 1;
    while (ok && !(uint8_t)*handled) {
        uint32_t has_entry;
        ok = cfp_private(ref, 0x2af38, next, NELEM(next), &has_entry);
        if (!ok || !(uint8_t)has_entry)
            break;
        ok = CL(current) && html_event_to_renderer(ref, CL(current), event, idle, handled);
    }
    const uint32_t finish[] = {traversal[0], UINT32_MAX};
    const int released = cfp_private(ref, 0x2af5c, finish, NELEM(finish), NULL);
    return ok && released;
}

static int carbon_HRIsHREvent(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    if (!ROMlib_carbon_probe_reference("HTMLRenderingLib.CL", "HRIsHREvent", &ref) || !ref.function)
        return ROMlib_carbon_probe_reference("CarbonLib", "HRIsHREvent", &ref) && ref.function &&
               ROMlib_carbon_invoke_frame(ref.function, call);
    if (!carbon_html_profile(&ref, 0x2aff0))
        return ROMlib_carbon_invoke_frame(ref.function, call);

    const uint32_t event = call->words[0], reset = 0;
    const Byte* record = event ? ROMlib_carbon_try_guest_memory(event, 16, 0) : NULL;
    if (!record)
        return carbon_html_result(call, false);

    _Alignas(16) uint32_t saved_port = 0;
    const uint32_t saved[] = {US_TO_SYN68K(&saved_port), UINT32_MAX};
    if (!cfp_private(&ref, 0x3bcf4, saved, 1, NULL))
        return 0;
    uint32_t handled = 0;
    int ok = cfp_private(&ref, 0x36f50, &reset, 1, NULL) &&
             html_event_visit_renderers(&ref, event, false, &handled);
    if (ok && !(uint8_t)handled) {
        uint16_t encoded;
        memcpy(&encoded, record, sizeof encoded);
        const uint16_t kind = CW(encoded);
        if (kind == 1)
            ok = cfp_private(&ref, 0x2b554, &event, 1, NULL) &&
                 cfp_private(&ref, 0x2b2b0, &event, 1, &handled);
        else if (kind == 2)
            ok = cfp_private(&ref, 0x2b4ec, &event, 1, &handled);
        else if (kind == 15 && record[2] == 0xfa)
            ok = cfp_private(&ref, 0x2b554, &event, 1, &handled);
        else if (kind == 0 || (kind >= 9 && kind < 23 && kind != 15) || kind > 23) {
            _Alignas(16) Byte available[16] = {0};
            const uint32_t args[] = {0, US_TO_SYN68K(available)};
            ok = cfp_private(&ref, 0x4ebc0, args, NELEM(args), NULL) &&
                 cfp_private(&ref, 0x2b554, args + 1, 1, NULL) &&
                 html_event_visit_renderers(&ref, event, true, &handled);
        }
    }
    const int restored = cfp_private(&ref, 0x3bd74, saved, NELEM(saved), NULL);
    return ok && restored && carbon_html_result(call, (uint8_t)handled);
}

static int carbon_HRDraw(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    if (!ROMlib_carbon_probe_reference("HTMLRenderingLib.CL", "HRDraw", &ref) || !ref.function)
        return ROMlib_carbon_probe_reference("CarbonLib", "HRDraw", &ref) && ref.function &&
               ROMlib_carbon_invoke_frame(ref.function, call);
    if (!carbon_html_profile(&ref, 0x2c038))
        return ROMlib_carbon_invoke_frame(ref.function, call);

    const uint32_t handle = call->words[0], region = call->words[1];
    uint32_t renderer, graphics, port;
    if (!carbon_html_renderer(&ref, handle, &renderer))
        return 0;
    if (!renderer)
        return carbon_html_result(call, paramErr);
    if (!cfp_get(handle + 8, &graphics) || !graphics || !carbon_html_method(graphics, 0x18, &graphics, 1, &port))
        return 0;

    _Alignas(16) uint32_t saved_port = 0, work_port = 0, theme_state = 0;
    _Alignas(16) Byte graphics_state[0x4c] = {0};
    const uint32_t saved[] = {US_TO_SYN68K(&saved_port), UINT32_MAX};
    const uint32_t working[] = {US_TO_SYN68K(&work_port), UINT32_MAX};
    const uint32_t state[] = {US_TO_SYN68K(graphics_state), port};
    const uint32_t theme[] = {US_TO_SYN68K(&theme_state), UINT32_MAX};
    const uint32_t default_theme[] = {theme[0], UINT32_MAX - 1};
    const uint32_t reset = 0;
    if (!cfp_private(&ref, 0x3bcf4, saved, 1, NULL))
        return 0;
    int ok = cfp_private(&ref, 0x4d768, &port, 1, NULL) && cfp_private(&ref, 0x36f50, &reset, 1, NULL);
    const int have_state = ok && cfp_private(&ref, 0x3c4d0, state, NELEM(state), NULL);
    const int have_working = have_state && cfp_private(&ref, 0x3bcf4, working, 1, NULL);
    const int have_theme = have_working && cfp_private(&ref, 0x4a1e0, theme, 1, NULL);
    uint32_t pending;
    ok = have_theme && cfp_private(&ref, 0x4a274, default_theme, NELEM(default_theme), NULL) &&
         cfp_private(&ref, 0x4a354, theme, NELEM(theme), NULL) &&
         carbon_html_method(graphics, 0xac, &graphics, 1, NULL) &&
         cfp_private(&ref, 0x26fd0, &renderer, 1, &pending);
    if (ok && (uint8_t)pending)
        ok = carbon_html_method(renderer, 0x110, &renderer, 1, NULL);
    const uint32_t draw[] = {graphics, region};
    if (ok)
        ok = carbon_html_method(graphics, 0x10c, draw, NELEM(draw), NULL);

    const uint32_t restore_state[] = {state[0], UINT32_MAX};
    const int restored_theme = !have_theme || cfp_private(&ref, 0x4a214, theme, NELEM(theme), NULL);
    const int restored_working = !have_working || cfp_private(&ref, 0x3bd74, working, NELEM(working), NULL);
    const int restored_state = !have_state || cfp_private(&ref, 0x3c520, restore_state, NELEM(restore_state), NULL);
    const int restored_port = cfp_private(&ref, 0x3bd74, saved, NELEM(saved), NULL);
    return ok && restored_theme && restored_working && restored_state && restored_port &&
           carbon_html_result(call, noErr);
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
