#include "AudioDecoder.h"

#include <cmath>
#include <cstring>
#include <stdexcept>

#ifdef __APPLE__
#include <AudioToolbox/AudioToolbox.h>
#include <CoreFoundation/CoreFoundation.h>
#elif defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX  // otherwise <windows.h> defines min/max macros that break std::min/std::max below
#endif
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <propvarutil.h>
#endif

namespace metronome {

namespace {

[[noreturn]] void fail(const std::string& message) {
    throw std::runtime_error(message);
}

}

#ifdef __APPLE__

std::vector<float> decodeAudioSegment(const std::string& path, double startSec, double endSec) {
    CFURLRef url = CFURLCreateFromFileSystemRepresentation(
        kCFAllocatorDefault, reinterpret_cast<const UInt8*>(path.c_str()),
        static_cast<CFIndex>(path.size()), false);
    if (!url) fail("Invalid media path: " + path);

    ExtAudioFileRef file = nullptr;
    OSStatus status = ExtAudioFileOpenURL(url, &file);
    CFRelease(url);
    if (status != noErr || !file) {
        fail("Could not open audio file (OSStatus " + std::to_string(status) +
             "). Path: " + path);
    }

    try {
        AudioStreamBasicDescription fileFormat = {};
        UInt32 propSize = sizeof(fileFormat);
        status = ExtAudioFileGetProperty(file, kExtAudioFileProperty_FileDataFormat, &propSize,
                                         &fileFormat);
        if (status != noErr) fail("Could not read audio file format.");

        SInt64 fileLengthFrames = 0;
        propSize = sizeof(fileLengthFrames);
        status = ExtAudioFileGetProperty(file, kExtAudioFileProperty_FileLengthFrames, &propSize,
                                         &fileLengthFrames);
        if (status != noErr) fail("Could not read audio file length.");

        AudioStreamBasicDescription client = {};
        client.mSampleRate = kAnalysisSampleRate;
        client.mFormatID = kAudioFormatLinearPCM;
        client.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked;
        client.mChannelsPerFrame = 1;
        client.mBitsPerChannel = 32;
        client.mFramesPerPacket = 1;
        client.mBytesPerFrame = sizeof(float);
        client.mBytesPerPacket = sizeof(float);
        status = ExtAudioFileSetProperty(file, kExtAudioFileProperty_ClientDataFormat,
                                         sizeof(client), &client);
        if (status != noErr) fail("Audio format conversion not available for this file.");

        const double fileDurationSec =
            fileFormat.mSampleRate > 0 ? static_cast<double>(fileLengthFrames) / fileFormat.mSampleRate : 0;
        if (startSec < 0) startSec = 0;
        if (endSec <= startSec || endSec > fileDurationSec) endSec = fileDurationSec;
        if (endSec <= startSec) fail("Empty audio segment requested.");

        const SInt64 seekFrame = static_cast<SInt64>(startSec * fileFormat.mSampleRate);
        status = ExtAudioFileSeek(file, seekFrame);
        if (status != noErr) fail("Could not seek to the clip in-point.");

        const size_t wantFrames = static_cast<size_t>((endSec - startSec) * kAnalysisSampleRate);
        std::vector<float> samples;
        samples.reserve(wantFrames);

        constexpr UInt32 kChunkFrames = 65536;
        std::vector<float> chunk(kChunkFrames);
        while (samples.size() < wantFrames) {
            UInt32 frames = static_cast<UInt32>(
                std::min<size_t>(kChunkFrames, wantFrames - samples.size()));
            AudioBufferList bufferList = {};
            bufferList.mNumberBuffers = 1;
            bufferList.mBuffers[0].mNumberChannels = 1;
            bufferList.mBuffers[0].mDataByteSize = frames * sizeof(float);
            bufferList.mBuffers[0].mData = chunk.data();

            status = ExtAudioFileRead(file, &frames, &bufferList);
            if (status != noErr) fail("Audio decode failed mid-file (OSStatus " +
                                      std::to_string(status) + ").");
            if (frames == 0) break;
            samples.insert(samples.end(), chunk.begin(), chunk.begin() + frames);
        }

        ExtAudioFileDispose(file);
        if (samples.empty()) fail("Decoded zero audio samples from this clip.");
        return samples;
    } catch (...) {
        ExtAudioFileDispose(file);
        throw;
    }
}

#elif defined(_WIN32)

namespace {

struct MFSession {
    MFSession() {
        HRESULT hr = MFStartup(MF_VERSION, MFSTARTUP_LITE);
        if (FAILED(hr)) fail("Media Foundation startup failed.");
    }
    ~MFSession() { MFShutdown(); }
};

template <typename T>
struct ComPtr {
    T* p = nullptr;
    ~ComPtr() { if (p) p->Release(); }
    T** operator&() { return &p; }
    T* operator->() { return p; }
    explicit operator bool() const { return p != nullptr; }
};

std::wstring widen(const std::string& utf8) {
    int len = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, nullptr, 0);
    std::wstring out(len > 0 ? len - 1 : 0, L'\0');
    if (len > 1) MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, out.data(), len);
    return out;
}

}

std::vector<float> decodeAudioSegment(const std::string& path, double startSec, double endSec) {
    MFSession session;

    ComPtr<IMFSourceReader> reader;
    HRESULT hr = MFCreateSourceReaderFromURL(widen(path).c_str(), nullptr, &reader);
    if (FAILED(hr)) fail("Could not open media file: " + path);

    reader->SetStreamSelection(MF_SOURCE_READER_ALL_STREAMS, FALSE);
    reader->SetStreamSelection(MF_SOURCE_READER_FIRST_AUDIO_STREAM, TRUE);

    ComPtr<IMFMediaType> type;
    hr = MFCreateMediaType(&type);
    if (FAILED(hr)) fail("Media type allocation failed.");
    type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
    type->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_Float);
    type->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 1);
    type->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND,
                    static_cast<UINT32>(kAnalysisSampleRate));
    type->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 32);
    hr = reader.p->SetCurrentMediaType(MF_SOURCE_READER_FIRST_AUDIO_STREAM, nullptr, type.p);
    if (FAILED(hr)) fail("This audio format cannot be converted for analysis.");

    if (startSec > 0) {
        PROPVARIANT var;
        InitPropVariantFromInt64(static_cast<LONGLONG>(startSec * 10000000.0), &var);
        hr = reader.p->SetCurrentPosition(GUID_NULL, var);
        PropVariantClear(&var);
        if (FAILED(hr)) fail("Could not seek to the clip in-point.");
    }

    const bool haveEnd = endSec > startSec;
    const size_t wantFrames =
        haveEnd ? static_cast<size_t>((endSec - startSec) * kAnalysisSampleRate) : SIZE_MAX;

    std::vector<float> samples;
    while (samples.size() < wantFrames) {
        DWORD flags = 0;
        ComPtr<IMFSample> sample;
        hr = reader.p->ReadSample(MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, nullptr, &flags,
                                  nullptr, &sample);
        if (FAILED(hr)) fail("Audio decode failed mid-file.");
        if (flags & MF_SOURCE_READERF_ENDOFSTREAM) break;
        if (!sample) continue;

        ComPtr<IMFMediaBuffer> buffer;
        if (FAILED(sample.p->ConvertToContiguousBuffer(&buffer))) continue;
        BYTE* data = nullptr;
        DWORD bytes = 0;
        if (SUCCEEDED(buffer.p->Lock(&data, nullptr, &bytes))) {
            const float* f = reinterpret_cast<const float*>(data);
            size_t frames = bytes / sizeof(float);
            if (wantFrames != SIZE_MAX) frames = std::min(frames, wantFrames - samples.size());
            samples.insert(samples.end(), f, f + frames);
            buffer.p->Unlock();
        }
    }

    if (samples.empty()) fail("Decoded zero audio samples from this clip.");
    return samples;
}

#else

std::vector<float> decodeAudioSegment(const std::string&, double, double) {
    fail("Audio decoding is not implemented on this platform.");
}

#endif

}
