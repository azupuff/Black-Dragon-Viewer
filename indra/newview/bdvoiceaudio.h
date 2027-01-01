#pragma once

#include <string>
#include <vector>

namespace BDVoiceAudio
{
struct Device
{
    std::string uid;
    std::string label;
    bool isVirtual;
    bool operator==(const Device&) const = default;
};
enum class Phase { Locked, Recording, Recorded, Playing, Reviewed, Armed, Live };
struct State
{
    Phase phase;
    float peak;
    float seconds;
    std::string message;
};

// All calls except the WebRTC sink run on the viewer main thread.
std::vector<Device> devices(bool inputs);
State status();
void lock(const std::string& reason = {});
void record(const std::string& uid);
void listen(const std::string& output);
bool approve(const std::string& uid);
bool transmit(bool enabled);
void poll();
}
