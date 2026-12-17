#pragma once
#include <boost/json.hpp>
#include <sys/socket.h>
#include <sys/un.h>
#include <fcntl.h>
#include <unistd.h>
#include <cstdlib>
#include <cstring>

// Discord desktop local RPC. One small nonblocking exchange per viewer tick.
// macOS arm64 and the Discord IPC header are both little endian.
class BDDiscordIPC
{
    int fd = -1;
    bool ready = false, sharedLocation = false;
    double nextUpdate = 0;
    double retry = 0, deadline = 0;
    std::string incoming, last;
    unsigned sequence = 0;

    bool frame(uint32_t opcode, const std::string& body)
    {
        uint32_t header[] = {opcode, static_cast<uint32_t>(body.size())};
        std::string packet(reinterpret_cast<char*>(header), sizeof(header));
        packet += body;
        return send(fd, packet.data(), packet.size(), 0) == ssize_t(packet.size());
    }

    bool activity(boost::json::value data)
    {
        return frame(1, boost::json::serialize(boost::json::object{
            {"cmd","SET_ACTIVITY"}, {"nonce",std::to_string(++sequence)},
            {"args",{{"pid",getpid()}, {"activity",std::move(data)}}}}));
    }

    bool connectDesktop()
    {
        const char* temp = getenv("TMPDIR");
        for (auto dir : {temp, static_cast<const char*>("/tmp")})
        {
            if (!dir || *dir != '/') continue;
            for (int i = 0; i < 10; ++i)
            {
                sockaddr_un addr{};
                addr.sun_family = AF_UNIX;
                auto path = std::string(dir) + (dir[strlen(dir)-1]=='/' ? "" : "/")
                          + "discord-ipc-" + std::to_string(i);
                if (path.size() >= sizeof(addr.sun_path)) continue;
                strcpy(addr.sun_path, path.c_str());
                fd = socket(AF_UNIX, SOCK_STREAM, 0);
                if (fd < 0) return false;
                int on = 1;
                uid_t uid;
                gid_t gid;
                if (!fcntl(fd,F_SETFL,O_NONBLOCK) && !fcntl(fd,F_SETFD,FD_CLOEXEC)
                    && !setsockopt(fd,SOL_SOCKET,SO_NOSIGPIPE,&on,sizeof(on))
                    && !connect(fd,reinterpret_cast<sockaddr*>(&addr),sizeof(addr))
                    && !getpeereid(fd,&uid,&gid) && uid == geteuid())
                    return frame(0,R"({"v":1,"client_id":"1583217794332369007"})");
                close(fd);
                fd = -1;
            }
        }
        return false;
    }

    bool receive()
    {
        char buffer[8192];
        auto n = recv(fd,buffer,sizeof(buffer),0);
        if (n <= 0) return n < 0 && (errno == EAGAIN || errno == EINTR);
        incoming.append(buffer,n);
        while (incoming.size() >= 8)
        {
            uint32_t header[2];
            memcpy(header,incoming.data(),8);
            if (header[1] > 65536) return false;
            if (incoming.size() < 8 + header[1]) break;
            auto body = incoming.substr(8,header[1]);
            incoming.erase(0,8 + header[1]);
            if (header[0] == 3)
            {
                if (!frame(4,body)) return false;
                continue;
            }
            if (header[0] != 1) return false;
            boost::system::error_code ec;
            auto result = boost::json::parse(body,ec);
            if (ec || !result.is_object()) return false;
            auto event = result.as_object().if_contains("evt");
            if (event && *event == "ERROR") return false;
            if (event && *event == "READY") ready = true;
            auto nonce = result.as_object().if_contains("nonce");
            if (nonce && nonce->is_string() && nonce->as_string() == std::to_string(sequence).c_str()) status = "Discord acknowledged";
        }
        return true;
    }

public:
    std::string status = "Off";
    void stop()
    {
        if (fd >= 0)
        {
            if (ready && !last.empty()) activity(nullptr);
            close(fd);
        }
        fd = -1;
        ready = sharedLocation = false;
        nextUpdate = 0;
        incoming.clear();
        last.clear();
        retry = 0;
        status = "Off";
    }

    void tick(double now, const boost::json::object& payload, bool hasLocation)
    {
        if (now < retry) return;
        if (fd < 0)
        {
            deadline = now + 10;
            status = "Connecting";
            if (connectDesktop()) return;
        }
        else if (receive() && (ready || now < deadline))
        {
            if (!ready) return;
            auto key = boost::json::serialize(payload);
            if (key == last) return;
            // Coalesce movement. Clear a previous location immediately on privacy transitions.
            if (now < nextUpdate && !(sharedLocation && !hasLocation)) return;
            if (activity(payload))
            {
                last = std::move(key);
                nextUpdate = now + 15;
                sharedLocation = hasLocation;
                status = "Updating";
                return;
            }
        }
        stop();
        retry = now + 15;
        status = "Disconnected - retrying";
    }
};
