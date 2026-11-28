// Copyright (C) 2026 Lucas Ho
// SPDX-License-Identifier: AGPL-3.0-or-later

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

// COM has to be initialized on every thread that touches Media Foundation, and
// MFStartup does not do it for you. analyze_beats runs decodeAudioSegment on a
// freshly spawned std::thread (see module.cpp), so without this the very first
// MFCreateSourceReaderFromURL fails with CO_E_NOTINITIALIZED.
struct ComSession {
    bool owned = false;
    ComSession() {
        const HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        // Already initialized on this thread under another model: usable, but
        // it is not ours to uninitialize.
        if (hr == RPC_E_CHANGED_MODE) return;
        if (FAILED(hr)) fail("COM initialization failed.");
        owned = true;
    }
    ~ComSession() { if (owned) CoUninitialize(); }
    ComSession(const ComSession&) = delete;
    ComSession& operator=(const ComSession&) = delete;
};

struct MFSession {
    MFSession() {
        HRESULT hr = MFStartup(MF_VERSION, MFSTARTUP_LITE);
        if (FAILED(hr)) fail("Media Foundation startup failed.");
    }
    ~MFSession() { MFShutdown(); }
    MFSession(const MFSession&) = delete;
    MFSession& operator=(const MFSession&) = delete;
};

template <typename T>
struct ComPtr {
    T* p = nullptr;
    ComPtr() = default;
    // Copying would Release the same interface twice.
    ComPtr(const ComPtr&) = delete;
    ComPtr& operator=(const ComPtr&) = delete;
    ~ComPtr() { reset(); }
    void reset() { if (p) { p->Release(); p = nullptr; } }
    T** operator&() { reset(); return &p; }
    T* operator->() const { return p; }
    explicit operator bool() const { return p != nullptr; }
};

// Releases the buffer lock even if copying the samples out throws.
struct BufferLock {
    IMFMediaBuffer* buffer = nullptr;
    BYTE* data = nullptr;
    DWORD bytes = 0;
    explicit BufferLock(IMFMediaBuffer* b) {
        if (b && SUCCEEDED(b->Lock(&data, nullptr, &bytes))) buffer = b;
    }
    ~BufferLock() { if (buffer) buffer->Unlock(); }
    BufferLock(const BufferLock&) = delete;
    BufferLock& operator=(const BufferLock&) = delete;
    explicit operator bool() const { return buffer != nullptr; }
};

std::wstring widen(const std::string& utf8) {
    int len = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, nullptr, 0);
    std::wstring out(len > 0 ? len - 1 : 0, L'\0');
    if (len > 1) MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, out.data(), len);
    return out;
}

}

std::vector<float> decodeAudioSegment(const std::string& path, double startSec, double endSec) {
    ComSession com;
    MFSession session;

    // Matches the macOS path: negative (and NaN) in-points start at the head.
    if (!(startSec >= 0)) startSec = 0;

    ComPtr<IMFSourceReader> reader;
    HRESULT hr = MFCreateSourceReaderFromURL(widen(path).c_str(), nullptr, &reader);
    if (FAILED(hr)) fail("Could not open media file: " + path);

    hr = reader->SetStreamSelection(MF_SOURCE_READER_ALL_STREAMS, FALSE);
    if (SUCCEEDED(hr))
        hr = reader->SetStreamSelection(MF_SOURCE_READER_FIRST_AUDIO_STREAM, TRUE);
    if (FAILED(hr)) fail("This file has no audio stream that can be read.");

    ComPtr<IMFMediaType> type;
    hr = MFCreateMediaType(&type);
    if (FAILED(hr)) fail("Media type allocation failed.");

    constexpr UINT32 kChannels = 1;
    constexpr UINT32 kBitsPerSample = 32;
    constexpr UINT32 kBlockAlign = kChannels * (kBitsPerSample / 8);
    hr = type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
    if (SUCCEEDED(hr)) hr = type->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_Float);
    if (SUCCEEDED(hr)) hr = type->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, kChannels);
    if (SUCCEEDED(hr))
        hr = type->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND,
                             static_cast<UINT32>(kAnalysisSampleRate));
    if (SUCCEEDED(hr)) hr = type->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, kBitsPerSample);
    // Some decoders reject a float output type unless the frame geometry is
    // spelled out as well.
    if (SUCCEEDED(hr)) hr = type->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, kBlockAlign);
    if (SUCCEEDED(hr))
        hr = type->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND,
                             static_cast<UINT32>(kAnalysisSampleRate) * kBlockAlign);
    if (SUCCEEDED(hr)) hr = type->SetUINT32(MF_MT_ALL_SAMPLES_INDEPENDENT, TRUE);
    if (FAILED(hr)) fail("Could not describe the analysis audio format.");

    hr = reader->SetCurrentMediaType(MF_SOURCE_READER_FIRST_AUDIO_STREAM, nullptr, type.p);
    if (FAILED(hr)) fail("This audio format cannot be converted for analysis.");

    if (startSec > 0) {
        PROPVARIANT var;
        InitPropVariantFromInt64(static_cast<LONGLONG>(startSec * 10000000.0), &var);
        hr = reader->SetCurrentPosition(GUID_NULL, var);
        PropVariantClear(&var);
        if (FAILED(hr)) fail("Could not seek to the clip in-point.");
    }

    const bool haveEnd = endSec > startSec;
    const size_t wantFrames =
        haveEnd ? static_cast<size_t>((endSec - startSec) * kAnalysisSampleRate) : SIZE_MAX;

    std::vector<float> samples;
    if (haveEnd) samples.reserve(wantFrames);

    while (samples.size() < wantFrames) {
        DWORD flags = 0;
        ComPtr<IMFSample> sample;
        hr = reader->ReadSample(MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, nullptr, &flags,
                                nullptr, &sample);
        if (FAILED(hr)) fail("Audio decode failed mid-file.");
        if (flags & MF_SOURCE_READERF_ERROR) fail("Audio decode reported a stream error.");
        if (flags & MF_SOURCE_READERF_ENDOFSTREAM) break;
        // A gap or stream tick yields no sample; keep reading.
        if (!sample) continue;

        ComPtr<IMFMediaBuffer> buffer;
        if (FAILED(sample->ConvertToContiguousBuffer(&buffer))) continue;

        BufferLock lock(buffer.p);
        if (!lock) continue;
        const float* f = reinterpret_cast<const float*>(lock.data);
        size_t frames = lock.bytes / sizeof(float);
        if (wantFrames != SIZE_MAX) frames = std::min(frames, wantFrames - samples.size());
        samples.insert(samples.end(), f, f + frames);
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
