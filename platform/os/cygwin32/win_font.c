/*+===================================================================
  File:      win_font.c

  Summary:   Enumerate installed Windows fonts and rasterize glyphs for the classic Font Manager and QuickDraw.

  Classes:   None.

  Functions: ROMlib_win_font_set_directory, ROMlib_win_font_families, ROMlib_win_font_strike,
             ROMlib_win_font_shutdown, ROMlib_win_text_mask

  Origin:    Existing repository source in executor/src/config/os/cygwin32; original attribution and provenance comments
             are preserved below.

  Copyright and Legal notices: File-specific notices, where present, are retained below. License reference: COPYING.
===================================================================+*/

/* Scalable host glyphs for enlarged classic bitmap text. No host window is
   created: a monochrome DIB supplies a mask to the normal QuickDraw blitter. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rsys/winfont.h"

#define FONT_CACHE_SIZE 12

int ROMlib_win_fonts_enabled;

typedef struct {
    int (*visit)(const unsigned char* name, const void* face, void* context);
    void* context;
} font_family_visitor;

static int CALLBACK visit_font_family(const LOGFONTW* font, const TEXTMETRICW* metrics, DWORD type, LPARAM context)
{
    font_family_visitor* visitor = (void*)context;
    unsigned char name[LF_FACESIZE + 1];
    WCHAR roundtrip[LF_FACESIZE];
    int length;

    (void)metrics;
    if (!(type & TRUETYPE_FONTTYPE) || font->lfFaceName[0] == L'@')
        return 1;
    length = WideCharToMultiByte(10000, 0, font->lfFaceName, -1, (char*)name + 1, sizeof name - 1, NULL, NULL);
    if (length < 2 || !MultiByteToWideChar(10000, 0, (char*)name + 1, length, roundtrip, LF_FACESIZE) ||
        wcscmp(roundtrip, font->lfFaceName))
        return 1;
    name[0] = length - 1;
    return visitor->visit(name, font->lfFaceName, visitor->context);
}

void ROMlib_win_font_families(int (*visit)(const unsigned char* name, const void* face, void* context), void* context)
{
    HDC dc = CreateCompatibleDC(NULL);
    if (!dc)
        return;
    LOGFONTW query = {.lfCharSet = DEFAULT_CHARSET};
    font_family_visitor visitor = {visit, context};
    EnumFontFamiliesExW(dc, &query, visit_font_family, (LPARAM)&visitor, 0);
    DeleteDC(dc);
}

static void font_word(unsigned char* output, int value)
{
    output[0] = (unsigned)value >> 8;
    output[1] = value;
}

unsigned char* ROMlib_win_font_strike(const void* face, int size, size_t* length)
{
    enum { first = 32, count = 256 - first + 1, glyph_capacity = 1024, header_size = 26 };
    typedef struct {
        GLYPHMETRICS metrics;
        unsigned char bits[glyph_capacity];
    } glyph;
    const MAT2 identity = {.eM11.value = 1, .eM22.value = 1};
    HDC dc = CreateCompatibleDC(NULL);
    HFONT font = NULL;
    HGDIOBJ previous = NULL;
    glyph* glyphs = NULL;
    unsigned char* output = NULL;
    TEXTMETRICW metrics;
    WCHAR actual[LF_FACESIZE], characters[count];
    WORD indices[count];
    int ascent, descent, kern = 0, max_advance = 0, max_width = 0, width = 0;

    if (!dc)
        return NULL;
    font = CreateFontW(-size, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_ONLY_PRECIS,
                       CLIP_DEFAULT_PRECIS, NONANTIALIASED_QUALITY, DEFAULT_PITCH, face);
    if (!font)
        goto done;
    previous = SelectObject(dc, font);
    if (!previous || previous == HGDI_ERROR || !GetTextMetricsW(dc, &metrics) ||
        !GetTextFaceW(dc, LF_FACESIZE, actual) || CompareStringOrdinal(face, -1, actual, -1, TRUE) != CSTR_EQUAL)
        goto done;
    for (int i = 0; i < count - 1; ++i) {
        char byte = first + i;
        if (!MultiByteToWideChar(10000, 0, &byte, 1, &characters[i], 1))
            goto done;
    }
    characters[count - 1] = L'?';
    if (GetGlyphIndicesW(dc, characters, count, indices, GGI_MARK_NONEXISTING_GLYPHS) == GDI_ERROR ||
        indices['A' - first] == 0xffff || indices['a' - first] == 0xffff || indices[count - 1] == 0xffff)
        goto done;
    glyphs = calloc(count, sizeof *glyphs);
    if (!glyphs)
        goto done;
    ascent = metrics.tmAscent;
    descent = metrics.tmDescent;
    for (int i = 0; i < count; ++i) {
        glyph* current = glyphs + i;
        GLYPHMETRICS* gm = &current->metrics;
        WORD index = indices[i] == 0xffff ? indices[count - 1] : indices[i];
        DWORD bytes = GetGlyphOutlineW(dc, index, GGO_BITMAP | GGO_GLYPH_INDEX, gm, glyph_capacity, current->bits,
                                       &identity);
        if (bytes == GDI_ERROR &&
            GetGlyphOutlineW(dc, index, GGO_METRICS | GGO_GLYPH_INDEX, gm, 0, NULL, &identity) != GDI_ERROR &&
            gm->gmBlackBoxX <= 1 && gm->gmBlackBoxY <= 1) {
            /* GDI can report a one-pixel box for spaces with no bitmap. */
            gm->gmBlackBoxX = gm->gmBlackBoxY = 0;
            bytes = 0;
        }
        unsigned stride = (gm->gmBlackBoxX + 31) / 32 * 4;
        if (bytes == GDI_ERROR || bytes > glyph_capacity || gm->gmBlackBoxX > 255 || gm->gmBlackBoxY > 255 ||
            stride * gm->gmBlackBoxY > bytes || gm->gmCellIncX < 0 || gm->gmCellIncX > 254 ||
            gm->gmptGlyphOrigin.x < -127 || gm->gmptGlyphOrigin.x > 127 ||
            gm->gmptGlyphOrigin.y < -127 || gm->gmptGlyphOrigin.y > 127)
            goto done;
        int bottom = (int)gm->gmBlackBoxY - gm->gmptGlyphOrigin.y;
        if (bottom > descent)
            descent = bottom;
        if (gm->gmptGlyphOrigin.y > ascent)
            ascent = gm->gmptGlyphOrigin.y;
        if (gm->gmptGlyphOrigin.x < kern)
            kern = gm->gmptGlyphOrigin.x;
        if (gm->gmCellIncX > max_advance)
            max_advance = gm->gmCellIncX;
        if ((int)gm->gmBlackBoxX > max_width)
            max_width = gm->gmBlackBoxX;
        width += gm->gmBlackBoxX;
    }
    int row_words = (width + 15) / 16;
    int height = ascent + descent;
    int bitmap_words = row_words * height;
    if (!width || width > 65535 || height <= 0 || height > 255 || bitmap_words + count + 6 > 32767)
        goto done;
    *length = header_size + 2 * (bitmap_words + 2 * (count + 1));
    output = calloc(1, *length);
    if (!output)
        goto done;
    int words[] = {0x9000, first, 255, max_advance, kern, -descent, max_width, height,
                   bitmap_words + count + 6, ascent, descent, metrics.tmExternalLeading, row_words};
    for (int i = 0; i < header_size / 2; ++i)
        font_word(output + i * 2, words[i]);
    unsigned char* bitmap = output + header_size;
    unsigned char* locations = bitmap + 2 * bitmap_words;
    unsigned char* advances = locations + 2 * (count + 1);
    int offset = 0;
    for (int i = 0; i < count; ++i) {
        const glyph* current = glyphs + i;
        const GLYPHMETRICS* gm = &current->metrics;
        unsigned stride = (gm->gmBlackBoxX + 31) / 32 * 4;
        int top = ascent - gm->gmptGlyphOrigin.y;
        font_word(locations + 2 * i, offset);
        font_word(advances + 2 * i, (gm->gmptGlyphOrigin.x - kern) * 256 + gm->gmCellIncX);
        for (unsigned y = 0; y < gm->gmBlackBoxY; ++y) {
            unsigned char* row = bitmap + (top + y) * row_words * 2;
            for (unsigned x = 0; x < gm->gmBlackBoxX; ++x)
                if (current->bits[y * stride + x / 8] & (0x80 >> (x % 8)))
                    row[(offset + x) / 8] |= 0x80 >> ((offset + x) % 8);
        }
        offset += gm->gmBlackBoxX;
    }
    font_word(locations + 2 * count, offset);
    font_word(advances + 2 * count, 0xffff);
done:
    free(glyphs);
    if (previous && previous != HGDI_ERROR)
        SelectObject(dc, previous);
    if (font)
        DeleteObject(font);
    DeleteDC(dc);
    return output;
}

static struct {
    HFONT font;
    unsigned family, style;
    int size;
} font_cache[FONT_CACHE_SIZE];

static unsigned next_font;
static const char* font_directory;

void ROMlib_win_font_set_directory(const char* installation)
{
    font_directory = installation;
}

/* Private registrations live for the host process. The GDI handles in the
   cache can be discarded between guest launches without reloading the files. */
static int register_family(unsigned family)
{
    static const char* files[][5] = {
        {"Times-Roman", "Times-Bold", "Times-Italic", "Times-BoldItalic", NULL},
        {"Helvetica", "Helvetica-Bold", NULL},
        {"Courier", "Courier-Bold", NULL},
    };
    static unsigned registered[3];
    unsigned i = registered[family];

    if (!font_directory)
        return 0;
    for (; files[family][i]; ++i) {
        char path[strlen(font_directory) + sizeof "/fonts/Times-BoldItalic.ttf"];
        sprintf(path, "%s/fonts/%s.ttf", font_directory, files[family][i]);
        if (!AddFontResourceExA(path, FR_PRIVATE, NULL))
            return 0;
        ++registered[family];
    }
    return 1;
}

void ROMlib_win_font_shutdown(void)
{
    unsigned i;
    for (i = 0; i < FONT_CACHE_SIZE; ++i)
        if (font_cache[i].font)
            DeleteObject(font_cache[i].font);
    memset(font_cache, 0, sizeof font_cache);
    next_font = 0;
}

static HFONT host_font(unsigned family, int size, unsigned style)
{
    static const WCHAR* faces[] = {L"Times", L"Helvetica", L"Courier"};
    HFONT font;
    unsigned i;
    for (i = 0; i < FONT_CACHE_SIZE; ++i)
        if (font_cache[i].font && font_cache[i].family == family && font_cache[i].size == size &&
            font_cache[i].style == style)
            return font_cache[i].font;
    if (!register_family(family))
        return NULL;
    font = CreateFontW(-size, 0, 0, 0, style & 1 ? FW_BOLD : FW_NORMAL, !!(style & 2), !!(style & 4), FALSE,
                       DEFAULT_CHARSET, OUT_TT_ONLY_PRECIS, CLIP_DEFAULT_PRECIS, NONANTIALIASED_QUALITY, DEFAULT_PITCH,
                       faces[family]);
    if (!font)
        return NULL;
    i = next_font++ % FONT_CACHE_SIZE;
    if (font_cache[i].font)
        DeleteObject(font_cache[i].font);
    font_cache[i].font = font;
    font_cache[i].family = family;
    font_cache[i].size = size;
    font_cache[i].style = style;
    return font;
}

unsigned char* ROMlib_win_text_mask(const char* family, int size, unsigned style, const unsigned char* text, int count,
                                    const int* positions, int x, int baseline, int width, int height, int* pitch_out)
{
    struct {
        BITMAPINFOHEADER header;
        RGBQUAD colors[2];
    } info = {0};

    WCHAR wide[1024];
    int advances[1024];
    HDC dc = NULL;
    HBITMAP bitmap = NULL;
    HGDIOBJ old_bitmap = NULL, old_font = NULL;
    HFONT font;
    void* dib = NULL;
    unsigned char* result = NULL;
    unsigned family_id;
    int pitch, i;
    size_t bytes;

    if (!family || !text || !positions || !pitch_out || count <= 0 || count > 1024 || size <= 0 || size > 512 ||
        style & ~7U || width <= 0 || width > 8192 || height <= 0 || height > 4096 || x < -65535 || x > 65535 ||
        baseline < -65535 || baseline > 65535)
        return NULL;
    if (!strcmp(family, "Times"))
        family_id = 0;
    else if (!strcmp(family, "Helvetica"))
        family_id = 1;
    else if (!strcmp(family, "Courier"))
        family_id = 2;
    else
        return NULL;
    /* Classic bitmap fonts may assign pictures to control characters. */
    for (i = 0; i < count; ++i)
        if (text[i] < 32 || text[i] == 127)
            return NULL;
    if (MultiByteToWideChar(10000, 0, (const char*)text, count, wide, count) != count)
        return NULL;
    for (i = 0; i < count; ++i) {
        long long advance = (long long)positions[i + 1] - positions[i];
        if (advance < -32767 || advance > 32767)
            return NULL;
        advances[i] = (int)advance;
    }
    font = host_font(family_id, size, style);
    if (!font || !(dc = CreateCompatibleDC(NULL)))
        return NULL;
    pitch = (width + 31) / 32 * 4;
    bytes = (size_t)pitch * height;
    info.header.biSize = sizeof info.header;
    info.header.biWidth = width;
    info.header.biHeight = -height;
    info.header.biPlanes = 1;
    info.header.biBitCount = 1;
    info.header.biCompression = BI_RGB;
    info.header.biClrUsed = 2;
    info.colors[1].rgbRed = 255;
    info.colors[1].rgbGreen = 255;
    info.colors[1].rgbBlue = 255;
    bitmap = CreateDIBSection(dc, (BITMAPINFO*)&info, DIB_RGB_COLORS, &dib, NULL, 0);
    if (!bitmap || !dib)
        goto done;
    old_bitmap = SelectObject(dc, bitmap);
    if (!old_bitmap || old_bitmap == HGDI_ERROR)
        goto done;
    old_font = SelectObject(dc, font);
    if (!old_font || old_font == HGDI_ERROR)
        goto done;
    memset(dib, 0, bytes);
    if (SetTextColor(dc, RGB(255, 255, 255)) == CLR_INVALID || !SetBkMode(dc, TRANSPARENT) ||
        SetTextAlign(dc, TA_LEFT | TA_BASELINE | TA_NOUPDATECP) == GDI_ERROR ||
        !ExtTextOutW(dc, x, baseline, 0, NULL, wide, count, advances) || !GdiFlush())
        goto done;
    result = malloc(bytes);
    if (result) {
        memcpy(result, dib, bytes);
        /* Clear unused bits and row padding regardless of GDI implementation. */
        for (i = 0; i < height; ++i) {
            unsigned char* row = result + (size_t)i * pitch;
            int used = (width + 7) / 8;
            if (width & 7)
                row[used - 1] &= 0xff << (8 - (width & 7));
            memset(row + used, 0, pitch - used);
        }
        *pitch_out = pitch;
    }
done:
    if (old_font && old_font != HGDI_ERROR)
        SelectObject(dc, old_font);
    if (old_bitmap && old_bitmap != HGDI_ERROR)
        SelectObject(dc, old_bitmap);
    if (bitmap)
        DeleteObject(bitmap);
    DeleteDC(dc);
    return result;
}
