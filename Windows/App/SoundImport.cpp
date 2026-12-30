// Decode only the bytes that the user selected. Media Foundation receives
// a bounded memory stream with sockets disabled, never a URL or filename.
#include "SoundFormat.hpp"
#include "UpdatePackage.hpp"
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <shlwapi.h>
#include <cwctype>

namespace win::sounds {
namespace {
constexpr char formatError[] = "This audio format is unavailable. Try a PCM WAV, AIFF or CAF file.";
constexpr char corrupt[] = "Shadow couldn’t decode this sound. Choose a complete, unprotected audio file.";
constexpr char localError[] = "Choose a regular audio file stored on this PC.";
constexpr char durationError[] = "Choose a sound that lasts 30 seconds or less.";
void need(bool v, const char *error = corrupt) {
    if (!v) throw std::runtime_error(error);
}
struct Module {
    HMODULE h;
    explicit Module(const wchar_t *name) : h(LoadLibraryExW(name, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32)) {}
    ~Module() { if (h) FreeLibrary(h); }
    template<class Fn> Fn function(const char *name) {
        const auto f = h ? GetProcAddress(h, name) : nullptr;
        need(f != nullptr, formatError);
        return reinterpret_cast<Fn>(f);
    }
};
struct Media {
    Module platform{L"mfplat.dll"}, decoder{L"mfreadwrite.dll"};
    using OpenStream = HRESULT(WINAPI *)(IStream *, IMFByteStream **);
    decltype(&MFShutdown) done = platform.function<decltype(&MFShutdown)>("MFShutdown");
    Media() {
        const auto start = platform.function<decltype(&MFStartup)>("MFStartup");
        need(SUCCEEDED(start(MF_VERSION, MFSTARTUP_NOSOCKET)), formatError);
    }
    ~Media() { done(); }
};
struct Apartment {
    HRESULT result = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    ~Apartment() { if (SUCCEEDED(result)) CoUninitialize(); }
};
// An MP3 decoder may return all the padded packets. Honor a gapless tag
// only when its exact untrimmed count agrees with the decoded frames.
void unpad(std::string_view bytes, std::vector<float> &audio) {
    if (bytes.size() < 12) return;
    const auto word = [&](size_t at) {
        uint32_t v = 0;
        for (int j = 0; j < 4; ++j) v = (v << 8) | uint8_t(bytes[at + j]);
        return v;
    };
    size_t start = 0;
    if (bytes.substr(0, 3) == "ID3") {
        for (int i = 6; i < 10; ++i) {
            if (uint8_t(bytes[i]) >= 128) return;
            start = start * 128 + uint8_t(bytes[i]);
        }
        start += bytes[3] == 4 && (bytes[5] & 16) ? 20 : 10;
    }
    if (start + 4 > bytes.size()) return;
    const auto h = word(start);
    if ((h & 0xffe60000) != 0xffe20000 || ((h >> 19) & 3) == 1) return;
    const bool original = ((h >> 19) & 3) == 3, mono = ((h >> 6) & 3) == 3;
    const size_t mark = start + 4 + (original ? (mono ? 17 : 32) : (mono ? 9 : 17));
    if (mark + 12 > bytes.size() || (bytes.substr(mark, 4) != "Xing" && bytes.substr(mark, 4) != "Info")) return;
    const auto flags = word(mark + 4);
    if (!(flags & 1) || flags > 15 || uint64_t(word(mark + 8)) * (original ? 1152 : 576) != audio.size())
        return;
    const size_t tag = mark + 12 + ((flags & 2) ? 4 : 0) + ((flags & 4) ? 100 : 0) + ((flags & 8) ? 4 : 0);
    if (tag + 25 > bytes.size() || (bytes.substr(tag, 4) != "LAME" && bytes.substr(tag, 4) != "Lavc")) return;
    const auto padding = word(tag + 21) >> 8;
    const auto first = padding >> 12, last = padding & 4095;
    if (!first || first > 1152 || last > 2304 || first + last >= audio.size()) return;
    audio.resize(audio.size() - last);
    audio.erase(audio.begin(), audio.begin() + first);
}
Samples media(const std::string &bytes, const wchar_t *type, bool mp3 = false) {
    Apartment com;
    need(SUCCEEDED(com.result) || com.result == RPC_E_CHANGED_MODE, formatError);
    Media mf;
    Ref<IStream> data;
    *data.put() = SHCreateMemStream(reinterpret_cast<const BYTE *>(bytes.data()), UINT(bytes.size()));
    Ref<IMFByteStream> stream;
    const auto open = mf.platform.function<Media::OpenStream>("MFCreateMFByteStreamOnStream");
    need(data && SUCCEEDED(open(data.get(), stream.put())), formatError);
    if (auto attrs = stream.as<IMFAttributes>()) attrs->SetString(MF_BYTESTREAM_CONTENT_TYPE, type);
    const auto read = mf.decoder.function<decltype(&MFCreateSourceReaderFromByteStream)>("MFCreateSourceReaderFromByteStream");
    Ref<IMFSourceReader> reader;
    need(SUCCEEDED(read(stream.get(), nullptr, reader.put())), formatError);
    constexpr DWORD channel = MF_SOURCE_READER_FIRST_AUDIO_STREAM;
    need(SUCCEEDED(reader->SetStreamSelection(MF_SOURCE_READER_ALL_STREAMS, FALSE)) &&
         SUCCEEDED(reader->SetStreamSelection(channel, TRUE)));
    Ref<IMFMediaType> format;
    const auto create = mf.platform.function<decltype(&MFCreateMediaType)>("MFCreateMediaType");
    need(SUCCEEDED(create(format.put())) && SUCCEEDED(format->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio)) &&
         SUCCEEDED(format->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM)) &&
         SUCCEEDED(reader->SetCurrentMediaType(channel, nullptr, format.get())) &&
         SUCCEEDED(reader->GetCurrentMediaType(channel, format.put())), formatError);

    UINT32 hz = 0, channels = 0, bits = 0;
    GUID subtype{};
    need(SUCCEEDED(format->GetGUID(MF_MT_SUBTYPE, &subtype)) && subtype == MFAudioFormat_PCM &&
         SUCCEEDED(format->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, &hz)) && hz >= 8000 && hz <= 192000 &&
         SUCCEEDED(format->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS, &channels)) && channels && channels <= 8 &&
         SUCCEEDED(format->GetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, &bits)) &&
         (bits == 16 || bits == 24 || bits == 32), formatError);
    const auto step = channels * (bits / 8);
    std::vector<float> mono;
    mono.reserve(hz);
    for (int block = 0; block < 32768; ++block) {
        Ref<IMFSample> sample;
        DWORD flags = 0;
        need(SUCCEEDED(reader->ReadSample(channel, 0, nullptr, &flags, nullptr, sample.put())) &&
             !(flags & (MF_SOURCE_READERF_ERROR | MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED |
                        MF_SOURCE_READERF_NATIVEMEDIATYPECHANGED)));
        if (sample) {
            DWORD n = 0;
            need(SUCCEEDED(sample->GetTotalLength(&n)) && n % step == 0);
            need(mono.size() + n / step <= size_t(hz) * 30 + (mp3 ? 3456 : 0), durationError);
            Ref<IMFMediaBuffer> buffer;
            need(SUCCEEDED(sample->ConvertToContiguousBuffer(buffer.put())));
            BYTE *p = nullptr;
            DWORD available = 0;
            const size_t first = mono.size();
            mono.resize(first + n / step);
            need(SUCCEEDED(buffer->Lock(&p, nullptr, &available)));
            if (!p || available != n) {
                buffer->Unlock();
                throw std::runtime_error(corrupt);
            }
            for (size_t at = first; at < mono.size(); ++at) {
                double sum = 0;
                for (unsigned c = 0; c < channels; ++c) {
                    uint32_t sampleBits = 0;
                    for (unsigned j = 0; j < bits; j += 8) sampleBits |= uint32_t(*p++) << j;
                    sum += int32_t(sampleBits << (32 - bits)) / 2147483648.;
                }
                mono[at] = float(sum / channels);
            }
            need(SUCCEEDED(buffer->Unlock()));
        }
        if (flags & MF_SOURCE_READERF_ENDOFSTREAM) {
            if (mp3) unpad(bytes, mono);
            need(mono.size() <= size_t(hz) * 30, durationError);
            return convert(mono, int(hz));
        }
    }
    throw std::runtime_error(corrupt);
}
std::string readLocal(const updates::Path &file) {
    need(file.is_absolute() && file.root_name().native().size() == 2 &&
         file.native().find_first_of(L":", 2) == wstring::npos && file.native().find(L'\0') == wstring::npos, localError);
    const auto drive = GetDriveTypeW(file.root_path().c_str());
    need(drive == DRIVE_FIXED || drive == DRIVE_REMOVABLE || drive == DRIVE_CDROM, localError);
    auto parent = file.root_path();
    for (const auto &part : file.parent_path().relative_path()) {
        need(part != L".." && part != L"." && updates::isPlain(parent /= part, true), localError);
    }
    const DWORD attributes = GetFileAttributesW(file.c_str());
    need(attributes != INVALID_FILE_ATTRIBUTES &&
             !(attributes & (FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT |
                             FILE_ATTRIBUTE_DEVICE | FILE_ATTRIBUTE_RECALL_ON_OPEN | FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS)),
         localError);
    updates::Handle h(CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                 FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_SEQUENTIAL_SCAN, nullptr));
    BY_HANDLE_FILE_INFORMATION info{};
    need(h && GetFileType(h.h) == FILE_TYPE_DISK && GetFileInformationByHandle(h.h, &info) &&
             !(info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_OFFLINE)),
         localError);
    need(!info.nFileSizeHigh && info.nFileSizeLow <= maxBytes, "Choose an audio file up to 64 MiB.");
    need(info.nFileSizeLow > 0);
    std::string bytes(info.nFileSizeLow, '\0');
    DWORD read = 0;
    need(ReadFile(h.h, bytes.data(), DWORD(bytes.size()), &read, nullptr) && read == bytes.size(), localError);
    return bytes;
}
} // namespace
Samples importFile(const wstring &localPath) {
    const updates::Path path(localPath);
    auto extension = path.extension().wstring();
    for (auto &c : extension) c = wchar_t(std::towlower(c));
    const bool wav = extension == L".wav" || extension == L".wave";
    const bool aiff = extension == L".aif" || extension == L".aiff" || extension == L".aifc";
    const bool caf = extension == L".caf";
    const bool m4a = extension == L".m4a", mp3 = extension == L".mp3", flac = extension == L".flac";
    need(wav || aiff || caf || m4a || mp3 || flac, "Choose WAV, MP3, M4A, FLAC, AIFF or CAF audio.");
    const auto bytes = readLocal(path);
    if (wav) return decodeWave(bytes);
    if (aiff || caf) return decodeInterchange(bytes, caf);
    if (mp3 && (bytes.starts_with("ID3") ||
                (bytes.size() > 4 && uint8_t(bytes[0]) == 255 && (uint8_t(bytes[1]) & 224) == 224)))
        return media(bytes, L"audio/mpeg", true);
    if (flac && bytes.starts_with("fLaC")) return media(bytes, L"audio/flac");
    if (m4a && bytes.size() >= 16 && bytes.compare(4, 4, "ftyp") == 0)
        return media(bytes, L"audio/mp4");
    throw std::runtime_error(corrupt);
}
} // namespace win::sounds
