// Offline regression test. No recording hardware, speakers, or network required.
#include "../bdvoiceaudio.mm"
#include <cassert>
using namespace BDVoiceAudio;
static std::atomic<unsigned> frames{0};
extern "C" void bdWebRTCFrame(const int16_t* samples)
{
    assert(samples[0]==8191);
    ++frames;
}

static void beginStream(unsigned hz, bool test)
{
    lock();
    cap.route={12345,double(hz),"synthetic"};
    cap.checked=cap.lastData=Clock::now();
    cap.testing=test;
    cap.written=cap.consumed=0;
    cap.state.phase=test ? Phase::Recording : Phase::Live;
    cap.active=cap.valid=true;
    cap.worker=std::thread(consume);
}
static void feed(unsigned hz, float sample, unsigned packets)
{
    std::array<float,1920*2> data{};
    for (unsigned i=0; i<data.size(); i+=2) {data[i]=sample; data[i+1]=-1.f;}
    AudioBufferList buffers{1,{{2,UInt32(2*sizeof(float)*hz/100),data.data()}}};
    for (unsigned i=0; i<packets; ++i)
    {
        while (cap.written-cap.consumed>10000 && cap.valid)
        {
            assert(Clock::now()-cap.checked<std::chrono::seconds(3));
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        collect(12345,nullptr,&buffers,nullptr,nullptr,nullptr,nullptr);
    }
}
int main()
{
    assert(!find("",true) && !find("Default",true));
    assert(!approve("") && !transmit(true));
    for (unsigned hz : {44100,48000,96000,192000,8000})
    {
        beginStream(hz,true);
        assert(!transmit(true));
        feed(hz,.25f,501);
        cap.worker.join();
        cap.checked=Clock::now();
        poll();
        assert(!frames && !cap.active && status().phase==Phase::Recorded);
        assert(status().seconds==5.f && cap.clip.back()==8191);
        assert(!approve("synthetic") && !transmit(true));
        changed(0,0,nullptr,nullptr);
        poll();
        assert(status().phase==Phase::Locked && !cap.valid && !transmit(true));
        assert(std::all_of(cap.clip.begin(),cap.clip.end(),[](auto s){return !s;}));
    }
    beginStream(48000,true);
    feed(48000,0.f,501);
    cap.worker.join();
    cap.checked=Clock::now();
    poll();
    assert(status().phase==Phase::Locked && !frames && status().message.find("No signal")!=std::string::npos);
    beginStream(48000,false);
    feed(48000,.25f,10);
    for (int i=0; !frames && i<100; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(2));
    assert(frames);
    changed(0,0,nullptr,nullptr);
    poll();
    unsigned n=frames;
    feed(48000,.25f,8);
    assert(!transmit(true) && frames==n && status().phase==Phase::Locked);
    beginStream(48000,false);
    collect(12346,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr);
    poll();
    assert(!cap.active && frames==n && status().phase==Phase::Locked);
    beginStream(48000,false);
    cap.lastData=Clock::now()-std::chrono::seconds(3);
    cap.lastWrite=0;
    poll();
    assert(!cap.active && status().phase==Phase::Locked);
    puts("Passed offline mic gating, local-only capture, rate conversion, silence, wipe and route change tests");
}
