/* Windows JPEG codec and ICC transform used by ColorSync image operations. */
#include "color_jpeg_codec.h"

#include <windows.h>
#include <icm.h>
#include <wincodec.h>
#include <cstdlib>
#include <cstring>
#include <memory>

namespace {

template<typename T>
struct ComPtr {
    T* value = nullptr;
    ~ComPtr()
    {
        if (value)
            value->Release();
    }
    T* operator->() const { return value; }
    explicit operator bool() const { return value != nullptr; }
    ComPtr() = default;
    ComPtr(const ComPtr&) = delete;
    ComPtr& operator=(const ComPtr&) = delete;
};

struct ComApartment {
    const HRESULT status = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ~ComApartment()
    {
        if (SUCCEEDED(status))
            CoUninitialize();
    }
};

struct ProfileSet {
    HPROFILE handles[3] = {};
    ~ProfileSet()
    {
        for (const HPROFILE handle : handles)
            if (handle)
                CloseColorProfile(handle);
    }
};

HPROFILE open_profile(const ROMlib_color_image_profile& input)
{
    if (input.bytes) {
        PROFILE memory = {PROFILE_MEMBUFFER, const_cast<unsigned char*>(input.bytes), input.length};
        return OpenColorProfileW(&memory, PROFILE_READ, FILE_SHARE_READ, OPEN_EXISTING);
    }
    wchar_t path[MAX_PATH];
    DWORD length = sizeof path;
    if (!GetStandardColorSpaceProfileW(nullptr, LCS_sRGB, path, &length))
        return nullptr;
    PROFILE standard = {PROFILE_FILENAME, path, static_cast<DWORD>((wcslen(path) + 1) * sizeof(wchar_t))};
    return OpenColorProfileW(&standard, PROFILE_READ, FILE_SHARE_READ, OPEN_EXISTING);
}

using Bytes = std::unique_ptr<unsigned char, decltype(&std::free)>;

uint16_t jpeg_icc_word(const unsigned char* bytes)
{
    return uint16_t(bytes[0]) << 8 | bytes[1];
}

uint32_t jpeg_icc_long(const unsigned char* bytes)
{
    return uint32_t(jpeg_icc_word(bytes)) << 16 | jpeg_icc_word(bytes + 2);
}

struct DeviceLinkTable {
    const unsigned char* inputs;
    const unsigned char* clut;
    const unsigned char* outputs;
    unsigned entry_size;
    unsigned grid;
    unsigned input_entries;
    unsigned output_entries;

    double sample(const unsigned char* table, unsigned index) const
    {
        return entry_size == 1 ? table[index] / 255.0 : jpeg_icc_word(table + 2 * index) / 65535.0;
    }

    double curve(const unsigned char* table, unsigned count, double value) const
    {
        const double position = value * (count - 1);
        const unsigned index = static_cast<unsigned>(position);
        if (index >= count - 1)
            return sample(table, count - 1);
        const double first = sample(table, index), second = sample(table, index + 1);
        return first + (second - first) * (position - index);
    }

    void convert(const unsigned char* input, unsigned char* output) const
    {
        unsigned base[3];
        double fractions[3];
        for (unsigned channel = 0; channel < 3; ++channel) {
            const unsigned char* table = inputs + channel * input_entries * entry_size;
            const double location = curve(table, input_entries, input[2 - channel] / 255.0) * (grid - 1);
            const unsigned index = static_cast<unsigned>(location);
            base[channel] = index < grid - 1 ? index : grid - 2;
            fractions[channel] = location - base[channel];
        }

        double rgb[3] = {};
        for (unsigned corner = 0; corner < 8; ++corner) {
            unsigned index = 0;
            double weight = 1.0;
            for (unsigned channel = 0; channel < 3; ++channel) {
                const bool upper = (corner >> channel) & 1;
                index = index * grid + base[channel] + upper;
                weight *= upper ? fractions[channel] : 1.0 - fractions[channel];
            }
            for (unsigned channel = 0; channel < 3; ++channel)
                rgb[channel] += weight * sample(clut, 3 * index + channel);
        }
        for (unsigned channel = 0; channel < 3; ++channel) {
            const unsigned char* table = outputs + channel * output_entries * entry_size;
            output[2 - channel] = static_cast<unsigned char>(255 * curve(table, output_entries, rgb[channel]) + 0.5);
        }
    }
};

bool get_device_link_table(const ROMlib_color_image_profile& profile, DeviceLinkTable& table)
{
    const unsigned char* data = profile.bytes;
    if (!data || profile.length < 132 || std::memcmp(data + 12, "linkRGB RGB ", 12))
        return false;
    const uint32_t length = jpeg_icc_long(data), count = jpeg_icc_long(data + 128);
    if (length > profile.length || length < 132 || count > (length - 132) / 12)
        return false;
    for (uint32_t i = 0; i < count; ++i) {
        const unsigned char* tag = data + 132 + 12 * i;
        if (std::memcmp(tag, "A2B0", 4))
            continue;

        const uint32_t offset = jpeg_icc_long(tag + 4), size = jpeg_icc_long(tag + 8);
        if (offset > length || size > length - offset || size < 48)
            return false;
        const unsigned char* lut = data + offset;
        const bool sixteen = !std::memcmp(lut, "mft2", 4);
        if ((!sixteen && std::memcmp(lut, "mft1", 4)) || (sixteen && size < 52) ||
            lut[8] != 3 || lut[9] != 3 || lut[10] < 2)
            return false;
        const unsigned entry_size = sixteen ? 2 : 1;
        const unsigned inputs = sixteen ? jpeg_icc_word(lut + 48) : 256;
        const unsigned outputs = sixteen ? jpeg_icc_word(lut + 50) : 256;
        const unsigned grid = lut[10], header = sixteen ? 52 : 48;
        const unsigned input_size = 3 * entry_size * inputs;
        const unsigned clut_size = 3 * entry_size * grid * grid * grid;
        const unsigned output_size = 3 * entry_size * outputs;
        if (inputs < 2 || outputs < 2 || header + input_size + clut_size + output_size > size)
            return false;
        const unsigned char* input_tables = lut + header;
        table = {input_tables, input_tables + input_size, input_tables + input_size + clut_size,
                 entry_size, grid, inputs, outputs};
        return true;
    }
    return false;
}

bool apply_profiles(const ROMlib_color_image_profile* profiles, unsigned count, unsigned quality, UINT width,
                    UINT height, UINT stride, unsigned char* input, unsigned char* output)
{
    DeviceLinkTable link;
    if (count == 1 && get_device_link_table(profiles[0], link)) {
        for (UINT y = 0; y < height; ++y)
            for (UINT x = 0; x < width; ++x) {
                const size_t offset = size_t(y) * stride + 3 * x;
                link.convert(input + offset, output + offset);
            }
        return true;
    }

    ProfileSet open;
    DWORD intents[3] = {};
    for (unsigned i = 0; i < count; ++i) {
        intents[i] = profiles[i].intent;
        open.handles[i] = open_profile(profiles[i]);
        if (!open.handles[i])
            return false;
    }
    const DWORD flags = quality == 2 ? BEST_MODE : quality == 1 ? FAST_TRANSLATE : NORMAL_MODE;
    const HTRANSFORM transform = CreateMultiProfileTransform(open.handles, count, intents, count, flags, INDEX_DONT_CARE);
    if (!transform)
        return false;
    const BOOL translated = TranslateBitmapBits(transform, input, BM_BGRTRIPLETS, width, height, stride,
                                                output, BM_BGRTRIPLETS, stride, nullptr, 0);
    DeleteColorTransform(transform);
    return translated != FALSE;
}

bool encode(IWICImagingFactory* factory, UINT width, UINT height, UINT stride, UINT amount, unsigned quality,
            unsigned char* pixels, unsigned char** output, size_t* length)
{
    ComPtr<IStream> stream;
    ComPtr<IWICBitmapEncoder> encoder;
    ComPtr<IWICBitmapFrameEncode> frame;
    ComPtr<IPropertyBag2> options;
    if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &stream.value)) ||
        FAILED(factory->CreateEncoder(GUID_ContainerFormatJpeg, nullptr, &encoder.value)) ||
        FAILED(encoder->Initialize(stream.value, WICBitmapEncoderNoCache)) ||
        FAILED(encoder->CreateNewFrame(&frame.value, &options.value)))
        return false;

    wchar_t quality_name[] = L"ImageQuality";
    PROPBAG2 property = {};
    property.pstrName = quality_name;
    VARIANT requested = {};
    requested.vt = VT_R4;
    requested.fltVal = quality == 2 ? 1.0f : quality == 1 ? 0.75f : 0.9f;
    if (FAILED(options->Write(1, &property, &requested)) ||
        FAILED(frame->Initialize(options.value)) || FAILED(frame->SetSize(width, height)))
        return false;
    WICPixelFormatGUID pixel_format = GUID_WICPixelFormat24bppBGR;
    if (FAILED(frame->SetPixelFormat(&pixel_format)) || !IsEqualGUID(pixel_format, GUID_WICPixelFormat24bppBGR) ||
        FAILED(frame->WritePixels(height, stride, amount, pixels)) ||
        FAILED(frame->Commit()) || FAILED(encoder->Commit()))
        return false;

    STATSTG information = {};
    HGLOBAL storage = nullptr;
    if (FAILED(stream->Stat(&information, STATFLAG_NONAME)) ||
        !information.cbSize.QuadPart || information.cbSize.QuadPart > INT32_MAX ||
        FAILED(GetHGlobalFromStream(stream.value, &storage)))
        return false;
    Bytes result(static_cast<unsigned char*>(std::malloc(static_cast<size_t>(information.cbSize.QuadPart))), &std::free);
    if (!result)
        return false;
    const void* bytes = GlobalLock(storage);
    if (!bytes)
        return false;
    std::memcpy(result.get(), bytes, static_cast<size_t>(information.cbSize.QuadPart));
    GlobalUnlock(storage);
    *output = result.release();
    *length = static_cast<size_t>(information.cbSize.QuadPart);
    return true;
}

} // namespace

int ROMlib_color_transform_jpeg(const unsigned char* input, size_t length, const ROMlib_color_image_profile* profiles,
                                unsigned count, unsigned quality, unsigned char** encoded, size_t* encoded_length)
{
    if (!input || !length || length > UINT32_MAX || !count || count > 3)
        return 0;
    ComApartment apartment;
    if (FAILED(apartment.status) && apartment.status != RPC_E_CHANGED_MODE)
        return 0;
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> converter;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory,
                                reinterpret_cast<void**>(&factory.value))) ||
        FAILED(factory->CreateStream(&stream.value)) ||
        FAILED(stream->InitializeFromMemory(const_cast<unsigned char*>(input), static_cast<DWORD>(length))) ||
        FAILED(factory->CreateDecoderFromStream(stream.value, nullptr, WICDecodeMetadataCacheOnDemand, &decoder.value)) ||
        FAILED(decoder->GetFrame(0, &frame.value)) || FAILED(factory->CreateFormatConverter(&converter.value)) ||
        FAILED(converter->Initialize(frame.value, GUID_WICPixelFormat24bppBGR, WICBitmapDitherTypeNone, nullptr,
                                     0, WICBitmapPaletteTypeCustom)))
        return 0;
    UINT width, height;
    if (FAILED(frame->GetSize(&width, &height)) || !width || !height || width > UINT32_MAX / 3)
        return 0;
    const UINT stride = width * 3;
    const uint64_t amount = static_cast<uint64_t>(stride) * height;
    if (amount > 256U * 1024 * 1024)
        return 0;
    Bytes pixels(static_cast<unsigned char*>(std::malloc(amount)), &std::free);
    Bytes translated(static_cast<unsigned char*>(std::malloc(amount)), &std::free);
    if (!pixels || !translated || FAILED(converter->CopyPixels(nullptr, stride, static_cast<UINT>(amount), pixels.get())) ||
        !apply_profiles(profiles, count, quality, width, height, stride, pixels.get(), translated.get()))
        return 0;
    return encode(factory.value, width, height, stride, static_cast<UINT>(amount), quality,
                  translated.get(), encoded, encoded_length);
}
