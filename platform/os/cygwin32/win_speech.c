/*+===================================================================
  File:      win_speech.c

  Summary:   Local Windows SAPI synthesis; COM stays on the emulation thread.

  Classes:   None.

  Functions: host_speech_close, host_speech_get_status, host_speech_open, host_speech_output_file, host_speech_pause,
             host_speech_queue, host_speech_resume, host_speech_set_rate, host_speech_set_volume, host_speech_shutdown,
             host_speech_speak, host_speech_stop, host_speech_voice_count, host_speech_voice_name

  Origin:    Existing repository source in executor/src/config/os/cygwin32; original attribution and provenance comments
             are preserved below.

  Copyright and Legal notices: File-specific notices, where present, are retained below. License reference: COPYING.
===================================================================+*/

/* Local Windows SAPI synthesis; COM stays on the emulation thread. */
#define COBJMACROS
#include <windows.h>
/* ROMAW has a minimal mmsystem.h shim; request the real audio format
   declarations explicitly before SAPI. */
#include <mmreg.h>
#include <sapi.h>
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>
#include "rsys/host_speech.h"

typedef struct speech_pronunciation {
    struct speech_pronunciation* next;
    WCHAR* word;
    WCHAR* phones;
    size_t word_length;
} speech_pronunciation;

struct host_speech_channel {
    struct host_speech_channel* next;
    ISpVoice* voice;
    int pitch;
    ISpStream* file;
    speech_pronunciation* pronunciations;
    int paused;
};

/* MinGW declares SPDFID_WaveFormatEx but does not export it from libsapi. */
static const GUID wave_format_ex = {0xc31adbae, 0x527f, 0x4ff5, {0xa2, 0x30, 0xf6, 0x2b, 0xb6, 0x1f, 0xf7, 0x0c}};
static IEnumSpObjectTokens* voices;
static host_speech_channel* channels;
static int com_owned, initialized, voice_count;
static int cleanup_registered;

static void speech_free_pronunciations(speech_pronunciation* item);

int host_speech_voice_count(void)
{
    if (initialized)
        return voice_count;
    if (!cleanup_registered) {
        if (atexit(host_speech_shutdown))
            return 0;
        cleanup_registered = 1;
    }
    initialized = 1;
    HRESULT error = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    if (FAILED(error) && error != RPC_E_CHANGED_MODE)
        return 0;
    com_owned = SUCCEEDED(error);
    ISpObjectTokenCategory* category = NULL;
    error = CoCreateInstance(&CLSID_SpObjectTokenCategory, NULL, CLSCTX_INPROC_SERVER, &IID_ISpObjectTokenCategory,
                             (void**)&category);
    if (SUCCEEDED(error))
        error = ISpObjectTokenCategory_SetId(category, SPCAT_VOICES, FALSE);
    if (SUCCEEDED(error))
        error = ISpObjectTokenCategory_EnumTokens(category, NULL, NULL, &voices);
    if (category)
        ISpObjectTokenCategory_Release(category);
    ULONG count = 0;
    if (voices && SUCCEEDED(IEnumSpObjectTokens_GetCount(voices, &count)))
        voice_count = count > 32767 ? 32767 : count;
    return voice_count;
}

int host_speech_voice_name(unsigned index, char* name, size_t capacity)
{
    if (!name || !capacity || capacity > INT_MAX || !index || index > (unsigned)host_speech_voice_count())
        return 0;
    ISpObjectToken* token = NULL;
    WCHAR* description = NULL;
    HRESULT error = IEnumSpObjectTokens_Item(voices, index - 1, &token);
    if (SUCCEEDED(error))
        error = ISpObjectToken_GetStringValue(token, NULL, &description);
    int count = FAILED(error) ? 0 : WideCharToMultiByte(10000, 0, description, -1, name, (int)capacity, "?", NULL);
    CoTaskMemFree(description);
    if (token)
        ISpObjectToken_Release(token);
    return count > 0;
}

host_speech_channel* host_speech_open(unsigned index)
{
    if (!host_speech_voice_count() || index > (unsigned)voice_count)
        return NULL;
    host_speech_channel* channel = calloc(1, sizeof *channel);
    if (!channel)
        return NULL;
    HRESULT error =
        CoCreateInstance(&CLSID_SpVoice, NULL, CLSCTX_INPROC_SERVER, &IID_ISpVoice, (void**)&channel->voice);
    if (SUCCEEDED(error) && index) {
        ISpObjectToken* token = NULL;
        error = IEnumSpObjectTokens_Item(voices, index - 1, &token);
        if (SUCCEEDED(error))
            error = ISpVoice_SetVoice(channel->voice, token);
        if (token)
            ISpObjectToken_Release(token);
    }
    if (FAILED(error)) {
        if (channel->voice)
            ISpVoice_Release(channel->voice);
        free(channel);
        return NULL;
    }
    channel->next = channels;
    channels = channel;
    return channel;
}

int host_speech_stop(host_speech_channel* channel)
{
    if (!channel)
        return 0;
    HRESULT error = ISpVoice_Speak(channel->voice, NULL, SPF_ASYNC | SPF_PURGEBEFORESPEAK, NULL);
    if (channel->paused) {
        HRESULT resumed = ISpVoice_Resume(channel->voice);
        if (FAILED(resumed))
            error = resumed;
        else
            channel->paused = 0;
    }
    return SUCCEEDED(error);
}

void host_speech_close(host_speech_channel* channel)
{
    host_speech_channel** link = &channels;
    while (*link && *link != channel)
        link = &(*link)->next;
    if (!*link)
        return;
    *link = channel->next;
    host_speech_stop(channel);
    ISpVoice_Release(channel->voice);
    if (channel->file) {
        ISpStream_Close(channel->file);
        ISpStream_Release(channel->file);
    }
    speech_free_pronunciations(channel->pronunciations);
    free(channel);
}

int host_speech_set_pitch(host_speech_channel* channel, int semitones)
{
    if (!channel || semitones < -10 || semitones > 10)
        return 0;
    channel->pitch = semitones;
    return 1;
}

static void speech_free_pronunciations(speech_pronunciation* item)
{
    while (item) {
        speech_pronunciation* next = item->next;
        free(item->word);
        free(item->phones);
        free(item);
        item = next;
    }
}

typedef struct {
    WCHAR* text;
    size_t length, capacity;
} speech_markup;

static int speech_append(speech_markup* xml, const WCHAR* text, size_t length)
{
    if (length > SIZE_MAX / sizeof *xml->text - xml->length - 1)
        return 0;
    size_t needed = xml->length + length + 1;
    if (needed > xml->capacity) {
        size_t capacity = xml->capacity ? xml->capacity : 64;
        while (capacity < needed && capacity <= SIZE_MAX / sizeof *xml->text / 2)
            capacity *= 2;
        if (capacity < needed)
            capacity = needed;
        WCHAR* replacement = realloc(xml->text, capacity * sizeof *replacement);
        if (!replacement)
            return 0;
        xml->text = replacement;
        xml->capacity = capacity;
    }
    wmemcpy(xml->text + xml->length, text, length);
    xml->length += length;
    xml->text[xml->length] = 0;
    return 1;
}

static int speech_append_text(speech_markup* xml, const WCHAR* input, size_t length)
{
    for (size_t i = 0; i < length; ++i) {
        WCHAR ch = input[i];
        const WCHAR* entity = ch == L'&' ? L"&amp;" : ch == L'<' ? L"&lt;" : ch == L'>' ? L"&gt;" : NULL;
        if (ch < 0x20 && ch != L'\t' && ch != L'\n' && ch != L'\r')
            ch = L' ';
        if (!speech_append(xml, entity ? entity : &ch, entity ? wcslen(entity) : 1))
            return 0;
    }
    return 1;
}

static const speech_pronunciation* speech_pronunciation_for(const host_speech_channel* channel,
                                                             const WCHAR* word, size_t length)
{
    for (const speech_pronunciation* item = channel->pronunciations; item; item = item->next)
        if (item->word_length == length &&
            CompareStringOrdinal(word, (int)length, item->word, (int)length, TRUE) == CSTR_EQUAL)
            return item;
    return NULL;
}

static WCHAR* speech_make_xml(const host_speech_channel* channel, const WCHAR* text, size_t length, int pitch)
{
    speech_markup xml = {0};
    if (pitch) {
        WCHAR prefix[48];
        int size = swprintf(prefix, 48, L"<pitch absmiddle=\"%d\">", pitch);
        if (size < 0 || !speech_append(&xml, prefix, size))
            goto failure;
    }
    for (size_t start = 0; start < length;) {
        if (!iswalnum(text[start])) {
            if (!speech_append_text(&xml, text + start++, 1))
                goto failure;
            continue;
        }
        size_t end = start + 1;
        while (end < length && (iswalnum(text[end]) ||
                               ((text[end] == L'\'' || text[end] == L'-') && end + 1 < length && iswalnum(text[end + 1]))))
            ++end;
        const speech_pronunciation* item = speech_pronunciation_for(channel, text + start, end - start);
        if (item && (!speech_append(&xml, L"<pron sym=\"", 11) ||
                     !speech_append(&xml, item->phones, wcslen(item->phones)) || !speech_append(&xml, L"\">", 2)))
            goto failure;
        if (!speech_append_text(&xml, text + start, end - start))
            goto failure;
        if (item && !speech_append(&xml, L"</pron>", 7))
            goto failure;
        start = end;
    }
    if (pitch && !speech_append(&xml, L"</pitch>", 8))
        goto failure;
    return xml.text;

failure:
    free(xml.text);
    return NULL;
}

static int speech_submit(host_speech_channel* channel, const char* text, size_t length, int interrupt)
{
    if (!channel || (length && !text) || length > INT_MAX || length > SIZE_MAX / sizeof(WCHAR) - 1)
        return 0;
    if (!length)
        return !interrupt || host_speech_stop(channel);
    WCHAR* wide = malloc((length + 1) * sizeof *wide);
    if (!wide)
        return 0;
    int count = MultiByteToWideChar(10000, 0, text, (int)length, wide, (int)length);
    if (!count) {
        free(wide);
        return 0;
    }
    for (int i = 0; i < count; ++i)
        if (!wide[i])
            wide[i] = L' ';
    wide[count] = 0;
    const int use_xml = channel->pitch || channel->pronunciations;
    WCHAR* xml = use_xml ? speech_make_xml(channel, wide, count, channel->pitch) : NULL;
    if (use_xml && !xml) {
        free(wide);
        return 0;
    }
    int stopped = !interrupt || host_speech_stop(channel);
    DWORD flags = SPF_ASYNC | (xml ? SPF_IS_XML : SPF_IS_NOT_XML);
    HRESULT error = stopped ? ISpVoice_Speak(channel->voice, xml ? xml : wide, flags, NULL) : E_FAIL;
    free(xml);
    free(wide);
    return SUCCEEDED(error);
}

/* SAPI 5 North American phone IDs translated to the Apple Speech Manager
   phoneme notation. The rhotic vowel has no single MacinTalk symbol. */
static const char* const speech_mac_phoneme[] = {
    "", "=", "!", " ", ",", ".", "?", "%", "1", "2",
    "AA", "AE", "UX", "AO", "AW", "AX", "AY", "b", "C", "d",
    "D", "EH", "AXr", "EY", "f", "g", "h", "IH", "IY", "J",
    "k", "l", "m", "n", "N", "OW", "OY", "p", "r", "s",
    "S", "t", "T", "UH", "UW", "v", "w", "y", "z", "Z",
};

static unsigned speech_dictionary_u16(const unsigned char* cursor)
{
    return ((unsigned)cursor[0] << 8) | cursor[1];
}

static uint32_t speech_dictionary_u32(const unsigned char* cursor)
{
    return ((uint32_t)speech_dictionary_u16(cursor) << 16) | speech_dictionary_u16(cursor + 2);
}

static WCHAR* speech_dictionary_phones(const unsigned char* source, size_t length)
{
    /* Generate SAPI phoneme names, with stress following its vowel. Word
       prominence and MacinTalk-only timing controls are voice-specific. */
    static const struct {
        const char* apple;
        const WCHAR* sapi;
    } names[] = {
        {"AA", L"aa"}, {"AE", L"ae"}, {"AO", L"ao"}, {"AW", L"aw"}, {"AX", L"ax"}, {"AY", L"ay"},
        {"EH", L"eh"}, {"EY", L"ey"}, {"IH", L"ih"}, {"IX", L"ih"}, {"IY", L"iy"}, {"OW", L"ow"},
        {"OY", L"oy"}, {"UH", L"uh"}, {"UW", L"uw"}, {"UX", L"ah"},
        {"C", L"ch"}, {"D", L"dh"}, {"J", L"jh"}, {"N", L"ng"}, {"S", L"sh"}, {"T", L"th"}, {"Z", L"zh"},
        {"%", L"_"}, {"=", L"-"},
    };
    WCHAR* result = malloc((length * 4 + 1) * sizeof *result);
    if (!result)
        return NULL;
    size_t out = 0;
    WCHAR stress = 0;
    for (size_t i = 0; i < length;) {
        unsigned char ch = source[i];
        if (ch == '1' || ch == '2')
            stress = ch;
        const WCHAR* name = NULL;
        size_t consumed = 1;
        WCHAR simple[2] = {(WCHAR)ch, 0};
        if (ch && strchr("bdfghklmnprstvwxyz", ch))
            name = simple;
        else
            for (unsigned entry = 0; entry < sizeof names / sizeof names[0]; ++entry) {
                const size_t width = strlen(names[entry].apple);
                if (width <= length - i && !memcmp(source + i, names[entry].apple, width)) {
                    name = names[entry].sapi;
                    consumed = width;
                    break;
                }
            }
        if (name) {
            if (out)
                result[out++] = L' ';
            size_t width = wcslen(name);
            wmemcpy(result + out, name, width);
            out += width;
            if (consumed == 2 && stress) {
                result[out++] = L' ';
                result[out++] = stress;
                stress = 0;
            }
        }
        i += consumed;
    }
    result[out] = 0;
    return result;
}

static int speech_american_voice(ISpObjectToken* token);

int host_speech_use_dictionary(host_speech_channel* channel, const void* reference, size_t length)
{
    enum { dictionary_header = 42, entry_header = 6, field_header = 4 };
    const unsigned char* bytes = reference;
    if (!channel || !bytes || length < dictionary_header || speech_dictionary_u32(bytes) != length ||
        memcmp(bytes + 4, "dict", 4) || speech_dictionary_u32(bytes + 8) != 1)
        return 0;
    if (speech_dictionary_u16(bytes + 12) || speech_dictionary_u16(bytes + 14) || speech_dictionary_u16(bytes + 16))
        return -2;
    ISpObjectToken* token = NULL;
    const HRESULT voice_status = ISpVoice_GetVoice(channel->voice, &token);
    const int supported_voice = SUCCEEDED(voice_status) && token && speech_american_voice(token);
    if (token)
        ISpObjectToken_Release(token);
    if (!supported_voice)
        return -2;

    speech_pronunciation* first = NULL;
    speech_pronunciation** tail = &first;
    size_t offset = dictionary_header;
    int status = 0;
    uint32_t count = speech_dictionary_u32(bytes + 38);
    for (uint32_t i = 0; i < count; ++i) {
        if (length - offset < entry_header)
            goto failure;
        const unsigned char* entry = bytes + offset;
        size_t extent = speech_dictionary_u16(entry);
        unsigned type = speech_dictionary_u16(entry + 2);
        unsigned fields = speech_dictionary_u16(entry + 4);
        if (extent < entry_header || (extent & 1) || extent > length - offset)
            goto failure;
        offset += extent;
        if (type != 0x21 && type != 0x22)
            continue;
        const unsigned char* word = NULL;
        const unsigned char* pronunciation = NULL;
        unsigned word_length = 0, pronunciation_length = 0;
        size_t field = entry_header;
        for (unsigned j = 0; j < fields; ++j) {
            if (extent - field < field_header)
                goto failure;
            unsigned width = speech_dictionary_u16(entry + field);
            unsigned field_type = speech_dictionary_u16(entry + field + 2);
            size_t padded = width + (width & 1);
            if (width < field_header || padded > extent - field)
                goto failure;
            if (field_type == 0x21) {
                word = entry + field + field_header;
                word_length = width - field_header;
            }
            else if (field_type == 0x22) {
                pronunciation = entry + field + field_header;
                pronunciation_length = width - field_header;
            }
            field += padded;
        }
        if (!word_length || !pronunciation_length)
            continue;
        speech_pronunciation* item = calloc(1, sizeof *item);
        if (!item) {
            status = -1;
            goto failure;
        }
        *tail = item;
        tail = &item->next;
        item->word = malloc(word_length * sizeof *item->word);
        item->phones = speech_dictionary_phones(pronunciation, pronunciation_length);
        if (!item->word || !item->phones) {
            status = -1;
            goto failure;
        }
        int count = MultiByteToWideChar(10000, 0, (const char*)word, word_length, item->word, word_length);
        if (!count || !*item->phones)
            goto failure;
        item->word_length = count;
    }
    if (offset != length)
        goto failure;
    *tail = channel->pronunciations;
    channel->pronunciations = first;
    return 1;

failure:
    speech_free_pronunciations(first);
    return status;
}

static int speech_american_voice(ISpObjectToken* token)
{
    ISpDataKey* attributes = NULL;
    WCHAR* locale = NULL;
    HRESULT error = ISpObjectToken_OpenKey(token, L"Attributes", &attributes);
    if (SUCCEEDED(error))
        error = ISpDataKey_GetStringValue(attributes, L"Language", &locale);
    WCHAR* end;
    int american = SUCCEEDED(error) && locale && wcstoul(locale, &end, 16) == 0x409 &&
                   (*end == 0 || *end == L';');
    CoTaskMemFree(locale);
    if (attributes)
        ISpDataKey_Release(attributes);
    return american;
}

int host_speech_phonemes(host_speech_channel* channel, const char* text, size_t length, char** output,
                         size_t* output_length)
{
    *output = NULL;
    *output_length = 0;
    if (!channel || (length && !text) || length > INT_MAX || length > SIZE_MAX / sizeof(WCHAR) - 1)
        return 0;
    if (!length)
        return 1;
    WCHAR* wide = malloc((length + 1) * sizeof *wide);
    if (!wide)
        return 0;
    int count = MultiByteToWideChar(10000, 0, text, (int)length, wide, (int)length);
    if (!count) {
        free(wide);
        return 0;
    }
    int needs_phonemes = 0;
    for (int i = 0; i < count; ++i) {
        if (!wide[i])
            wide[i] = L' ';
        needs_phonemes |= !!iswalnum(wide[i]);
    }
    wide[count] = 0;

    /* Use a separate voice and an in-memory audio stream. Conversion does not
       interrupt speech already queued on the channel or play any audio. */
    ISpObjectToken* token = NULL;
    ISpVoice* voice = NULL;
    IStream* memory = NULL;
    ISpStream* stream = NULL;
    WAVEFORMATEX format = {WAVE_FORMAT_PCM, 1, 22050, 44100, 2, 16, 0};
    HRESULT error = ISpVoice_GetVoice(channel->voice, &token);
    if (SUCCEEDED(error) && (!token || !speech_american_voice(token)))
        error = E_NOTIMPL;
    if (SUCCEEDED(error))
        error = CoCreateInstance(&CLSID_SpVoice, NULL, CLSCTX_INPROC_SERVER, &IID_ISpVoice, (void**)&voice);
    if (SUCCEEDED(error))
        error = ISpVoice_SetVoice(voice, token);
    if (SUCCEEDED(error))
        error = CreateStreamOnHGlobal(NULL, TRUE, &memory);
    if (SUCCEEDED(error))
        error = CoCreateInstance(&CLSID_SpStream, NULL, CLSCTX_INPROC_SERVER, &IID_ISpStream, (void**)&stream);
    if (SUCCEEDED(error))
        error = ISpStream_SetBaseStream(stream, memory, &wave_format_ex, &format);
    if (SUCCEEDED(error))
        error = ISpVoice_SetOutput(voice, (IUnknown*)stream, FALSE);
    const ULONGLONG interest = SPFEI(SPEI_PHONEME);
    if (SUCCEEDED(error))
        error = ISpVoice_SetInterest(voice, interest, interest);
    WCHAR* xml = NULL;
    if (SUCCEEDED(error) && channel->pronunciations) {
        xml = speech_make_xml(channel, wide, count, 0);
        if (!xml)
            error = E_OUTOFMEMORY;
    }
    if (SUCCEEDED(error))
        error = ISpVoice_Speak(voice, xml ? xml : wide, xml ? SPF_IS_XML : SPF_IS_NOT_XML, NULL);
    free(xml);

    char* phonemes = NULL;
    size_t total = 0, capacity = 0;
    int found_phoneme = 0;
    while (SUCCEEDED(error)) {
        SPEVENT event;
        ULONG fetched = 0;
        error = ISpVoice_GetEvents(voice, 1, &event, &fetched);
        if (FAILED(error) || !fetched)
            break;
        unsigned id = LOWORD(event.lParam);
        if (id >= sizeof speech_mac_phoneme / sizeof speech_mac_phoneme[0]) {
            error = E_NOTIMPL;
            break;
        }
        found_phoneme |= id >= 10;
        const char* name = speech_mac_phoneme[id];
        size_t width = strlen(name);
        if (total + width > INT32_MAX) {
            error = E_OUTOFMEMORY;
            break;
        }
        if (total + width > capacity) {
            size_t enlarged = capacity ? capacity * 2 : 64;
            char* buffer = realloc(phonemes, enlarged);
            if (!buffer) {
                error = E_OUTOFMEMORY;
                break;
            }
            phonemes = buffer;
            capacity = enlarged;
        }
        if (width) {
            memcpy(phonemes + total, name, width);
            total += width;
        }
    }
    if (voice)
        ISpVoice_Release(voice);
    if (stream)
        ISpStream_Release(stream);
    if (memory)
        IStream_Release(memory);
    if (token)
        ISpObjectToken_Release(token);
    free(wide);
    if (FAILED(error) || (needs_phonemes && !found_phoneme)) {
        free(phonemes);
        return 0;
    }
    *output = phonemes;
    *output_length = total;
    return 1;
}

int host_speech_speak(host_speech_channel* channel, const char* text, size_t length)
{
    return speech_submit(channel, text, length, 1);
}

int host_speech_queue(host_speech_channel* channel, const char* text, size_t length)
{
    return speech_submit(channel, text, length, 0);
}

int host_speech_pause(host_speech_channel* channel)
{
    if (!channel)
        return 0;
    if (channel->paused)
        return 1;
    if (FAILED(ISpVoice_Pause(channel->voice)))
        return 0;
    channel->paused = 1;
    return 1;
}

int host_speech_resume(host_speech_channel* channel)
{
    if (!channel)
        return 0;
    if (!channel->paused)
        return 1;
    if (FAILED(ISpVoice_Resume(channel->voice)))
        return 0;
    channel->paused = 0;
    return 1;
}

int host_speech_get_status(host_speech_channel* channel, host_speech_status* status)
{
    if (!channel || !status)
        return 0;
    SPVOICESTATUS current = {0};
    if (FAILED(ISpVoice_GetStatus(channel->voice, &current, NULL)))
        return 0;
    /* GetStatus alone reports inactive for file output. The completion event
     covers both file rendering and playback through a Windows audio device. */
    HANDLE completed = ISpVoice_SpeakCompleteEvent(channel->voice);
    DWORD state = completed ? WaitForSingleObject(completed, 0) : WAIT_FAILED;
    if (state != WAIT_TIMEOUT && state != WAIT_OBJECT_0)
        return 0;
    status->busy = state == WAIT_TIMEOUT;
    status->paused = channel->paused;
    status->position = current.ulInputWordPos;
    status->length = current.ulInputWordLen;
    return 1;
}

int host_speech_set_rate(host_speech_channel* channel, int rate)
{
    return channel && rate >= -10 && rate <= 10 && SUCCEEDED(ISpVoice_SetRate(channel->voice, rate));
}

int host_speech_set_volume(host_speech_channel* channel, unsigned volume)
{
    return channel && volume <= 100 && SUCCEEDED(ISpVoice_SetVolume(channel->voice, volume));
}

int host_speech_output_file(host_speech_channel* channel, const char* path)
{
    if (!channel || !path || !host_speech_stop(channel))
        return 0;
    int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, NULL, 0);
    WCHAR* wide = count > 0 ? malloc((size_t)count * sizeof *wide) : NULL;
    if (!wide)
        return 0;
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, wide, count);
    ISpStream* stream = NULL;
    HRESULT error = CoCreateInstance(&CLSID_SpStream, NULL, CLSCTX_INPROC_SERVER, &IID_ISpStream, (void**)&stream);
    static const GUID wave_format = {0xc31adbae, 0x527f, 0x4ff5, {0xa2, 0x30, 0xf6, 0x2b, 0xb6, 0x1f, 0xf7, 0x0c}};
    WAVEFORMATEX format = {WAVE_FORMAT_PCM, 1, 22050, 44100, 2, 16, 0};
    if (SUCCEEDED(error))
        error = ISpStream_BindToFile(stream, wide, SPFM_CREATE_ALWAYS, &wave_format, &format, 0);
    free(wide);
    if (SUCCEEDED(error))
        error = ISpVoice_SetOutput(channel->voice, (IUnknown*)stream, FALSE);
    if (SUCCEEDED(error)) {
        if (channel->file) {
            ISpStream_Close(channel->file);
            ISpStream_Release(channel->file);
        }
        channel->file = stream;
    }
    else if (stream)
        ISpStream_Release(stream);
    return SUCCEEDED(error);
}

struct host_speech_recognition {
    ISpRecognizer* engine;
    ISpRecoContext* context;
    ISpRecoGrammar* grammar;
    unsigned input_volume;
};

static HRESULT speech_recognition_set_input(ISpRecognizer* engine, const int16_t* pcm, size_t samples)
{
    if (!pcm) {
        ISpAudio* microphone = NULL;
        HRESULT status = CoCreateInstance(&CLSID_SpMMAudioIn, NULL, CLSCTX_INPROC_SERVER, &IID_ISpAudio,
                                           (void**)&microphone);
        if (SUCCEEDED(status))
            status = ISpRecognizer_SetInput(engine, (IUnknown*)microphone, TRUE);
        if (microphone)
            ISpAudio_Release(microphone);
        return status;
    }
    if (samples > ULONG_MAX / sizeof *pcm)
        return E_INVALIDARG;
    const ULONG length = (ULONG)(samples * sizeof *pcm);
    IStream* memory = NULL;
    ISpStream* input = NULL;
    HRESULT status = CreateStreamOnHGlobal(NULL, TRUE, &memory);
    ULONG written = 0;
    if (SUCCEEDED(status))
        status = IStream_Write(memory, pcm, length, &written);
    if (SUCCEEDED(status) && written != length)
        status = STG_E_WRITEFAULT;
    LARGE_INTEGER beginning = {0};
    if (SUCCEEDED(status))
        status = IStream_Seek(memory, beginning, STREAM_SEEK_SET, NULL);
    if (SUCCEEDED(status))
        status = CoCreateInstance(&CLSID_SpStream, NULL, CLSCTX_INPROC_SERVER, &IID_ISpStream, (void**)&input);
    WAVEFORMATEX format = {WAVE_FORMAT_PCM, 1, 22050, 44100, 2, 16, 0};
    if (SUCCEEDED(status))
        status = ISpStream_SetBaseStream(input, memory, &wave_format_ex, &format);
    if (SUCCEEDED(status))
        status = ISpRecognizer_SetInput(engine, (IUnknown*)input, TRUE);
    if (input)
        ISpStream_Release(input);
    if (memory)
        IStream_Release(memory);
    return status;
}

void host_recognition_close(host_speech_recognition* recognition)
{
    if (!recognition)
        return;
    if (recognition->engine)
        ISpRecognizer_SetRecoState(recognition->engine, SPRST_INACTIVE_WITH_PURGE);
    if (recognition->grammar)
        ISpRecoGrammar_Release(recognition->grammar);
    if (recognition->context)
        ISpRecoContext_Release(recognition->context);
    if (recognition->engine)
        ISpRecognizer_Release(recognition->engine);
    free(recognition);
}

host_speech_recognition* host_recognition_open(const int16_t* pcm, size_t samples)
{
    host_speech_voice_count(); /* Establish this thread's shared COM initialization. */
    host_speech_recognition* recognition = calloc(1, sizeof *recognition);
    if (!recognition)
        return NULL;
    HRESULT status = CoCreateInstance(&CLSID_SpInprocRecognizer, NULL, CLSCTX_INPROC_SERVER, &IID_ISpRecognizer,
                                       (void**)&recognition->engine);
    if (SUCCEEDED(status))
        status = ISpRecognizer_SetRecoState(recognition->engine, SPRST_INACTIVE);
    if (SUCCEEDED(status))
        status = speech_recognition_set_input(recognition->engine, pcm, samples);
    if (SUCCEEDED(status))
        status = ISpRecognizer_CreateRecoContext(recognition->engine, &recognition->context);
    const ULONGLONG events = SPFEI(SPEI_PHRASE_START) | SPFEI(SPEI_RECOGNITION) |
                             SPFEI(SPEI_FALSE_RECOGNITION) | SPFEI(SPEI_END_SR_STREAM) | SPFEI(SPEI_SR_AUDIO_LEVEL);
    if (SUCCEEDED(status))
        status = ISpRecoContext_SetInterest(recognition->context, events, events);
    if (SUCCEEDED(status))
        status = ISpRecoContext_CreateGrammar(recognition->context, 1, &recognition->grammar);
    if (SUCCEEDED(status))
        status = ISpRecoGrammar_ResetGrammar(recognition->grammar, 0x0409);
    if (FAILED(status)) {
        host_recognition_close(recognition);
        return NULL;
    }
    return recognition;
}

void* host_recognition_rule(host_speech_recognition* recognition, uint32_t token, int root)
{
    SPSTATEHANDLE state = NULL;
    const DWORD attributes = SPRAF_Dynamic | (root ? SPRAF_TopLevel : 0);
    const HRESULT status = ISpRecoGrammar_GetRule(recognition->grammar, NULL, token, attributes, TRUE, &state);
    return SUCCEEDED(status) ? state : NULL;
}

void* host_recognition_state(host_speech_recognition* recognition, void* initial)
{
    SPSTATEHANDLE state = NULL;
    const HRESULT status = ISpRecoGrammar_CreateNewState(recognition->grammar, initial, &state);
    return SUCCEEDED(status) ? state : NULL;
}

int host_recognition_word(host_speech_recognition* recognition, void* from, void* to, const char* text, size_t length)
{
    if (!length)
        return SUCCEEDED(ISpRecoGrammar_AddWordTransition(recognition->grammar, from, to, NULL, NULL,
                                                           SPWT_LEXICAL, 1.0f, NULL));
    if (!text || length > INT_MAX || length > SIZE_MAX / sizeof(WCHAR) - 1)
        return 0;
    WCHAR* wide = malloc((length + 1) * sizeof *wide);
    if (!wide)
        return 0;
    int count = MultiByteToWideChar(10000, 0, text, (int)length, wide, (int)length);
    HRESULT status = E_INVALIDARG;
    if (count) {
        wide[count] = 0;
        status = ISpRecoGrammar_AddWordTransition(recognition->grammar, from, to, wide, L" ",
                                                  SPWT_LEXICAL, 1.0f, NULL);
    }
    free(wide);
    return SUCCEEDED(status);
}

int host_recognition_link(host_speech_recognition* recognition, void* from, void* to, void* rule)
{
    return SUCCEEDED(ISpRecoGrammar_AddRuleTransition(recognition->grammar, from, to, rule, 1.0f, NULL));
}

int host_recognition_start(host_speech_recognition* recognition, uint32_t top_rule)
{
    return SUCCEEDED(ISpRecoGrammar_Commit(recognition->grammar, 0)) &&
           SUCCEEDED(ISpRecoGrammar_SetRuleIdState(recognition->grammar, top_rule, SPRS_ACTIVE)) &&
           SUCCEEDED(ISpRecognizer_SetRecoState(recognition->engine, SPRST_ACTIVE));
}

unsigned host_recognition_input_volume(const host_speech_recognition* recognition)
{
    return recognition ? recognition->input_volume : 0;
}

host_recognition_event host_recognition_next(host_speech_recognition* recognition, char** recognized_text,
                                             size_t* recognized_length)
{
    *recognized_text = NULL;
    *recognized_length = 0;
    SPEVENT event;
    HRESULT status;
    for (unsigned levels = 0;; ++levels) {
        ULONG fetched = 0;
        status = ISpRecoContext_GetEvents(recognition->context, 1, &event, &fetched);
        if (FAILED(status))
            return host_recognition_failed;
        if (!fetched)
            return host_recognition_none;
        if (event.eEventId != SPEI_SR_AUDIO_LEVEL)
            break;
        recognition->input_volume = event.wParam > 100 ? 100 : (unsigned)event.wParam;
        if (levels == 15)
            return host_recognition_none;
    }

    host_recognition_event kind = host_recognition_none;
    if (event.eEventId == SPEI_PHRASE_START)
        kind = host_recognition_begin;
    else if (event.eEventId == SPEI_FALSE_RECOGNITION)
        kind = host_recognition_rejected;
    else if (event.eEventId == SPEI_END_SR_STREAM)
        kind = host_recognition_end;
    else if (event.eEventId == SPEI_RECOGNITION && event.lParam) {
        ISpRecoResult* result = (ISpRecoResult*)event.lParam;
        WCHAR* text = NULL;
        status = ISpRecoResult_GetText(result, SP_GETWHOLEPHRASE, SP_GETWHOLEPHRASE, FALSE, &text, NULL);
        int length = SUCCEEDED(status) && text ? WideCharToMultiByte(10000, 0, text, -1, NULL, 0, "?", NULL) : 0;
        char* converted = length ? malloc(length) : NULL;
        if (converted && WideCharToMultiByte(10000, 0, text, -1, converted, length, "?", NULL)) {
            *recognized_text = converted;
            *recognized_length = length - 1;
            kind = host_recognition_match;
        }
        else {
            free(converted);
            kind = host_recognition_failed;
        }
        CoTaskMemFree(text);
    }
    if (event.lParam && (event.elParamType == SPET_LPARAM_IS_OBJECT || event.elParamType == SPET_LPARAM_IS_TOKEN))
        IUnknown_Release((IUnknown*)event.lParam);
    else if (event.elParamType == SPET_LPARAM_IS_POINTER || event.elParamType == SPET_LPARAM_IS_STRING)
        CoTaskMemFree((void*)event.lParam);
    return kind;
}

void host_speech_shutdown(void)
{
    while (channels)
        host_speech_close(channels);
    if (voices)
        IEnumSpObjectTokens_Release(voices);
    voices = NULL;
    voice_count = initialized = 0;
    if (com_owned)
        CoUninitialize();
    com_owned = 0;
}
