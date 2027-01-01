// Copyright 2027 Black Dragon Mac contributors. SPDX-License-Identifier: LGPL-2.1-only
#include "bdvoiceaudio.h"
#import <AVFoundation/AVFoundation.h>
#include <AudioToolbox/AudioToolbox.h>
#include <CoreAudio/CoreAudio.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <thread>
#include <cstring>
#include <cstdio>

// Implemented in llwebrtc. The ADM's own capture path is disabled on Mac.
extern "C" void bdWebRTCFrame(const int16_t* samples);
namespace BDVoiceAudio
{
namespace
{
using Clock = std::chrono::steady_clock;
constexpr unsigned rate = 48000, frame = rate / 100, duration = 5;
constexpr unsigned capacity = 32768;
constexpr auto input = kAudioObjectPropertyScopeInput;
constexpr auto output = kAudioObjectPropertyScopeOutput;
constexpr auto global = kAudioObjectPropertyScopeGlobal;

template<typename T>
bool read(AudioObjectID id, AudioObjectPropertySelector prop, T& value, AudioObjectPropertyScope scope = global)
{
    AudioObjectPropertyAddress a{prop,scope,kAudioObjectPropertyElementMain};
    UInt32 bytes = sizeof(value);
    return AudioObjectGetPropertyData(id,&a,0,nullptr,&bytes,&value)==noErr && bytes==sizeof(value);
}
std::string property(AudioObjectID id, AudioObjectPropertySelector prop)
{
    CFStringRef s = nullptr;
    if (!read(id,prop,s) || !s) return {};
    char text[1024] = {};
    bool ok = CFStringGetCString(s,text,sizeof(text),kCFStringEncodingUTF8);
    CFRelease(s);
    return ok ? text : "";
}
std::vector<AudioDeviceID> all()
{
    AudioObjectPropertyAddress a{kAudioHardwarePropertyDevices,global,0};
    UInt32 size = 0;
    if (AudioObjectGetPropertyDataSize(kAudioObjectSystemObject,&a,0,nullptr,&size) || !size) return {};
    std::vector<AudioDeviceID> ids(size/sizeof(AudioDeviceID));
    if (AudioObjectGetPropertyData(kAudioObjectSystemObject,&a,0,nullptr,&size,ids.data())) return {};
    ids.resize(size/sizeof(AudioDeviceID));
    return ids;
}
bool available(AudioDeviceID id, bool in)
{
    UInt32 alive = 0, bytes = 0;
    AudioObjectPropertyAddress a{kAudioDevicePropertyStreams,in ? input : output,0};
    return read(id,kAudioDevicePropertyDeviceIsAlive,alive) && alive &&
        !AudioObjectGetPropertyDataSize(id,&a,0,nullptr,&bytes) && bytes;
}
AudioDeviceID find(const std::string& uid, bool in)
{
    if (uid.empty() || uid=="Default") return 0;
    AudioDeviceID found = 0;
    for (auto id: all())
        if (available(id,in) && property(id,kAudioDevicePropertyDeviceUID)==uid)
        {
            if (found) return 0;
            found = id;
        }
    return found;
}

struct Route
{
    AudioDeviceID id{};
    double hz{};
    std::string uid;
    bool operator==(const Route&) const = default;
};
Route resolve(const std::string& uid)
{
    auto id = find(uid,true);
    AudioStreamBasicDescription format{};
    if (!id || !read(id,kAudioDevicePropertyStreamFormat,format,input) ||
        format.mFormatID!=kAudioFormatLinearPCM || !(format.mFormatFlags & kAudioFormatFlagIsFloat)
        || format.mBitsPerChannel!=32 || !(format.mSampleRate>=8000 && format.mSampleRate<=192000)) return {};
    return {id,format.mSampleRate,uid};
}

// No system-default input, index lookup, device-name matching or automatic re-arm.
// The IOProc belongs to a specific CoreAudio device. Any route change invalidates
// both pending approval and live frames, even across a fast unplug/replug.
struct Capture
{
    std::atomic<bool> valid{false}, active{false};
    std::atomic<unsigned> written{0}, consumed{0}, recorded{0};
    std::atomic<float> peak{0};
    std::array<float,capacity> ring{};
    std::array<int16_t,rate*duration> clip{};
    std::thread worker;
    Route route;
    AudioDeviceIOProcID proc{};
    bool testing{};
    unsigned watched{};
    AudioQueueRef player{};
    std::atomic<bool> played{false};
    Clock::time_point start{}, checked{}, lastData{};
    unsigned lastWrite{};
    State state{Phase::Locked,0,0,"Locked. Select an input and test it before speaking."};
};
Capture cap;
constexpr AudioObjectPropertyAddress watch[] = {
    {kAudioHardwarePropertyDevices,global,0},
    {kAudioHardwarePropertyDefaultInputDevice,global,0},
    {kAudioDevicePropertyDeviceIsAlive,global,0},
    {kAudioDevicePropertyNominalSampleRate,global,0},
    {kAudioDevicePropertyStreamConfiguration,input,0}
};
AudioDeviceID watchedID(unsigned i) { return i<2 ? kAudioObjectSystemObject : cap.route.id; }
OSStatus changed(AudioObjectID,UInt32,const AudioObjectPropertyAddress*,void*)
{
    cap.valid.store(false);
    return noErr;
}

OSStatus collect(AudioDeviceID id,const AudioTimeStamp*,const AudioBufferList* buffers,
                 const AudioTimeStamp*,AudioBufferList*,const AudioTimeStamp*,void*)
{
    if (!cap.active.load() || !cap.valid.load()) return noErr;
    if (cap.testing && cap.recorded.load()==cap.clip.size()) return noErr;
    if (id!=cap.route.id || !buffers || !buffers->mNumberBuffers)
    {
        cap.valid.store(false);
        return noErr;
    }
    // Use the first input channel consistently, including for multichannel cables.
    const AudioBuffer& b=buffers->mBuffers[0];
    if (!b.mData || !b.mNumberChannels) return noErr;
    unsigned count = b.mDataByteSize/sizeof(float)/b.mNumberChannels;
    auto w=cap.written.load(std::memory_order_relaxed);
    if (count > capacity - (w - cap.consumed.load(std::memory_order_acquire)))
    {
        cap.valid.store(false);
        return noErr;
    }
    auto* data=static_cast<const float*>(b.mData);
    for (unsigned i=0;i<count;++i) cap.ring[(w+i)%capacity]=data[i*b.mNumberChannels];
    cap.written.store(w+count,std::memory_order_release);
    return noErr;
}

// Run resampling and WebRTC outside the realtime CoreAudio callback. Testing
// consumes the same mono stream but never calls the network sink.
void consume()
{
    double step=cap.route.hz/rate, phase=0;
    std::array<int16_t,frame> packet{};
    unsigned r=0, offset=0;
    float peak=0;
    while (cap.active.load() && cap.valid.load())
    {
        auto w=cap.written.load(std::memory_order_acquire);
        if (w-r < 2+unsigned(step))
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            continue;
        }
        float x=cap.ring[r%capacity], y=cap.ring[(r+1)%capacity];
        float sample=x+(y-x)*float(phase);
        phase+=step;
        r+=unsigned(phase);
        phase-=unsigned(phase);
        if (!std::isfinite(sample)) sample=0;
        peak=std::max(peak,std::abs(sample));
        packet[offset++]=int16_t(std::clamp(sample,-1.f,1.f)*32767);
        if (offset!=frame) continue;
        cap.consumed.store(r,std::memory_order_release);
        cap.peak.store(peak);
        peak=0;
        offset=0;
        if (!cap.valid.load() || !cap.active.load()) break;
        if (cap.testing)
        {
            unsigned n=cap.recorded.load();
            std::copy(packet.begin(),packet.end(),cap.clip.begin()+n);
            cap.recorded.store(n+frame);
            if (n+frame==cap.clip.size()) break;
        }
        else bdWebRTCFrame(packet.data());
    }
}
void stop()
{
    cap.active.store(false);
    if (cap.proc)
    {
        AudioDeviceStop(cap.route.id,cap.proc);
        AudioDeviceDestroyIOProcID(cap.route.id,cap.proc);
        cap.proc=nullptr;
    }
    if (cap.worker.joinable()) cap.worker.join();
    cap.ring.fill(0);
    cap.peak.store(0);
    if (cap.player)
    {
        AudioQueueDispose(cap.player,true);
        cap.player=nullptr;
    }
}
bool start(bool test)
{
    cap.testing=test;
    cap.written=cap.consumed=cap.lastWrite=0;
    cap.start=cap.lastData=cap.checked=Clock::now();
    if (!cap.valid || !cap.route.id || cap.route!=resolve(cap.route.uid)
        || AudioDeviceCreateIOProcID(cap.route.id,collect,nullptr,&cap.proc)
        || AudioDeviceStart(cap.route.id,cap.proc) || !cap.valid || cap.route!=resolve(cap.route.uid))
    {
        lock("Input unavailable. Check microphone access and test again.");
        return false;
    }
    cap.active=true;
    cap.worker=std::thread(consume);
    return true;
}
void playbackDone(void*, AudioQueueRef, AudioQueueBufferRef) { cap.played=true; }
}

std::vector<Device> devices(bool inputs)
{
    std::vector<Device> result;
    AudioDeviceID defaultID=0;
    read(kAudioObjectSystemObject,inputs ? kAudioHardwarePropertyDefaultInputDevice :
         kAudioHardwarePropertyDefaultOutputDevice,defaultID);
    for (auto id: all())
    {
        if (!available(id,inputs)) continue;
        std::string uid=property(id,kAudioDevicePropertyDeviceUID);
        if (uid.empty()) continue;
        std::string name=property(id,kAudioObjectPropertyName);
        UInt32 transport=0;
        read(id,kAudioDevicePropertyTransportType,transport);
        bool virt=transport==kAudioDeviceTransportTypeVirtual || transport==kAudioDeviceTransportTypeAggregate;
        // Test playback should go to headphones/speakers, never into a virtual cable.
        if (!inputs && virt) continue;
        Float64 hz=0;
        read(id,kAudioDevicePropertyNominalSampleRate,hz);
        char details[100];
        snprintf(details,sizeof(details),"  ·  %.1f kHz  ·  #%u%s%s",hz/1000,id,
                 virt ? "  ·  virtual" : "",id==defaultID ? "  ·  current default" : "");
        result.push_back({uid,name+details,virt});
    }
    return result;
}
State status()
{
    State state=cap.state;
    state.peak=cap.peak.load();
    state.seconds=cap.recorded.load()/float(rate);
    return state;
}
void lock(const std::string& reason)
{
    cap.valid=false;
    stop();
    while (cap.watched)
    {
        unsigned i=--cap.watched;
        AudioObjectRemovePropertyListener(watchedID(i),&watch[i],changed,nullptr);
    }
    cap.route={};
    cap.clip.fill(0);
    cap.recorded=0;
    cap.state={Phase::Locked,0,0,reason.empty() ? "Locked. Test and approve an input to use Speak." : reason};
}
void record(const std::string& uid)
{
    lock();
    if ([AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio]==AVAuthorizationStatusNotDetermined)
    {
        [AVCaptureDevice requestAccessForMediaType:AVMediaTypeAudio completionHandler:^(BOOL) {}];
        cap.state.message="Allow microphone access in macOS, then click Record again.";
        return;
    }
    if ([AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio]!=AVAuthorizationStatusAuthorized)
    {
        cap.state.message="Allow Black Dragon in System Settings > Privacy & Security > Microphone.";
        return;
    }
    cap.route=resolve(uid);
    if (!cap.route.id) return lock("Input missing or unsupported. Select an available input.");
    cap.valid=true;
    for (unsigned i=0;i<std::size(watch);++i)
    {
        if (AudioObjectAddPropertyListener(watchedID(i),&watch[i],changed,nullptr))
            return lock("Cannot monitor this input safely. Microphone locked.");
        ++cap.watched;
    }
    if (start(true)) cap.state={Phase::Recording,0,0,"Recording locally. Speak for five seconds."};
}
void listen(const std::string& outputUID)
{
    if ((cap.state.phase!=Phase::Recorded && cap.state.phase!=Phase::Reviewed) || !cap.valid) return;
    auto outputs=devices(false);
    if (outputUID==cap.route.uid || std::none_of(outputs.begin(),outputs.end(),
        [&](const Device& d){return d.uid==outputUID;})) return lock("Choose a separate playback device and test again.");
    AudioStreamBasicDescription format{rate,kAudioFormatLinearPCM,kAudioFormatFlagIsSignedInteger|kAudioFormatFlagIsPacked,2,1,2,1,16,0};
    cap.played=false;
    AudioQueueBufferRef buffer=nullptr;
    CFStringRef uid=CFStringCreateWithCString(nullptr,outputUID.c_str(),kCFStringEncodingUTF8);
    bool failed=!uid || AudioQueueNewOutput(&format,playbackDone,nullptr,nullptr,nullptr,0,&cap.player)
        || AudioQueueSetProperty(cap.player,kAudioQueueProperty_CurrentDevice,&uid,sizeof(uid))
        || AudioQueueAllocateBuffer(cap.player,sizeof(cap.clip),&buffer);
    if (uid) CFRelease(uid);
    if (failed) return lock("Playback device unavailable. Check your output and test again.");
    memcpy(buffer->mAudioData,cap.clip.data(),sizeof(cap.clip));
    buffer->mAudioDataByteSize=sizeof(cap.clip);
    if (!cap.valid || AudioQueueEnqueueBuffer(cap.player,buffer,0,nullptr) || AudioQueueStart(cap.player,nullptr))
        return lock("Playback failed. Select headphones and test again.");
    cap.start=Clock::now();
    cap.state={Phase::Playing,0,0,"Playing your local recording. Voice chat is muted."};
}
bool approve(const std::string& uid)
{
    if (cap.state.phase!=Phase::Reviewed || !cap.valid || uid!=cap.route.uid || cap.route!=resolve(uid)) return false;
    cap.clip.fill(0);
    cap.recorded=0;
    cap.state={Phase::Armed,0,0,"Approved for this session. Mic muted until you press Speak."};
    return true;
}
bool transmit(bool enabled)
{
    if (!enabled)
    {
        if (cap.state.phase==Phase::Live)
        {
            stop();
            cap.state={Phase::Armed,0,0,"Input approved. Mic muted."};
        }
        return false;
    }
    if (cap.state.phase==Phase::Live) return cap.valid.load();
    if (cap.state.phase!=Phase::Armed || !cap.valid || !start(false)) return false;
    cap.state={Phase::Live,0,0,"Microphone live. Press Mute & lock to stop."};
    return true;
}
void poll()
{
    auto p=cap.state.phase;
    if (p==Phase::Locked) return;
    const auto now=Clock::now();
    if (!cap.valid) return lock("Audio devices changed. Mic locked. Test the input again.");
    if (now-cap.checked>std::chrono::milliseconds(500))
    {
        cap.checked=now;
        if (resolve(cap.route.uid)!=cap.route) return lock("Input changed. Mic locked. Test again.");
    }
    if (p==Phase::Recording && cap.recorded==cap.clip.size())
    {
        stop();
        if (std::none_of(cap.clip.begin(),cap.clip.end(),[](int16_t s){return std::abs(int(s))>64;}))
            return lock("No signal detected. Check your routing and record again.");
        cap.state={Phase::Recorded,0,0,"Sample ready. Listen on headphones before approving."};
    }
    else if (p==Phase::Live || p==Phase::Recording)
    {
        if (cap.lastWrite!=cap.written.load()) { cap.lastWrite=cap.written.load(); cap.lastData=now; }
        if (now-cap.lastData>std::chrono::seconds(2)) lock("Audio stopped. Check the input and test again.");
    }
    else if (p==Phase::Playing)
    {
        if (cap.played && now-cap.start>=std::chrono::seconds(duration))
        {
            stop();
            cap.state={Phase::Reviewed,0,0,"Only approve if you heard the voice you intended."};
        }
        else if (now-cap.start>std::chrono::seconds(10)) lock("Playback interrupted. Test again.");
    }
}
}
