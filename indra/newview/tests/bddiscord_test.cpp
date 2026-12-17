// Standalone macOS test. Run via scripts/test-macos-discord.sh.
#include "bddiscordcard.h"
#include "bddiscordipc.h"
#include <cassert>
#include <iostream>
#include <set>

static void permissions()
{
    const char* keys[] = {"display","username","region","parcel","coords","visit",
                          "download","activity","timer","protect"};
    bd_discord::Context ctx{"Taking photos","Starling","example.resident","Test Island",
                            "Moonbase","12/34/56","Test%20Island",true,false,12345};
    for (unsigned bits = 0; bits < 1024; ++bits)
    {
        std::set<std::string> allowed;
        for (int i = 0; i < 10; ++i)
            if (bits & (1 << i)) allowed.insert(keys[i]);
        auto show = [&](const char* k) { return allowed.count(k) != 0; };
        for (bool current : {false,true})
        for (bool restricted : {false,true})
        {
            ctx.current = current;
            ctx.restricted = restricted;
            auto card = bd_discord::filter(ctx,show);
            auto text = boost::json::serialize(card.payload);
            auto has = [&](std::string needle) { return text.find(needle) != std::string::npos; };
            bool location = current && (!restricted || !show("protect"));
            bool coords = location && show("region") && show("coords");
            assert(has(ctx.display) == show("display"));
            assert(has(ctx.username) == show("username"));
            assert(has(ctx.activity) == show("activity"));
            assert(has(ctx.region) == (location && show("region")));
            assert(has(ctx.parcel) == (location && show("parcel")));
            assert(has(ctx.xyz) == coords);
            assert(has(ctx.escapedRegion) == (coords && show("visit")));
            assert(has("maps.secondlife.com") == (coords && show("visit")));
            assert(has("github.com") == show("download"));
            assert(has("timestamps") == show("timer"));
        }
    }
    ctx.display = std::string(127,'a') + "🐉";
    auto longCard = bd_discord::filter(ctx,[](const char*) { return true; });
    assert(longCard.state.size() == 127 && longCard.links == "Download Viewer");
}

static boost::json::value readFrame(int peer, uint32_t op)
{
    uint32_t header[2];
    assert(recv(peer,header,8,MSG_WAITALL) == 8);
    assert(header[0] == op && header[1] < 8192);
    std::string body(header[1],' ');
    assert(recv(peer,body.data(),body.size(),MSG_WAITALL) == ssize_t(body.size()));
    return boost::json::parse(body);
}

static void localSocket()
{
    alarm(5);
    char path[] = "/tmp/bdtest.XXXXXX";
    assert(mkdtemp(path) && !setenv("TMPDIR",path,1));
    sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    snprintf(addr.sun_path,sizeof(addr.sun_path),"%s/discord-ipc-0",path);
    int server = socket(AF_UNIX,SOCK_STREAM,0);
    assert(!bind(server,reinterpret_cast<sockaddr*>(&addr),sizeof(addr)));
    assert(!listen(server,1));
    BDDiscordIPC ipc;
    boost::json::object social{{"details","Second Life"},{"state","Test Island"}};
    boost::json::object priv{{"details","Second Life"}};
    ipc.tick(1,social,true);
    int peer = accept(server,nullptr,nullptr);
    assert(readFrame(peer,0).at("client_id") == "1583217794332369007");
    auto reply = [&](uint32_t op,std::string body) {
        uint32_t header[] = {op,uint32_t(body.size())};
        assert(write(peer,header,8)==8);
        assert(write(peer,body.data(),body.size()) == ssize_t(body.size()));
    };
    reply(1,R"({"evt":"READY"})");
    ipc.tick(2,social,true);
    assert(readFrame(peer,1).at("args").at("activity") == social);
    reply(1,R"({"nonce":"1","evt":null})");
    reply(3,"{}");
    ipc.tick(3,social,true);
    assert(ipc.status == "Discord acknowledged");
    readFrame(peer,4);
    ipc.tick(4,priv,false);
    assert(readFrame(peer,1).at("args").at("activity") == priv);
    ipc.stop();
    assert(readFrame(peer,1).at("args").at("activity").is_null());
    close(peer);

    // A restarted client can fragment its handshake across multiple ticks.
    ipc.tick(5,priv,false);
    peer = accept(server,nullptr,nullptr);
    readFrame(peer,0);
    std::string ready = R"({"evt":"READY"})";
    uint32_t header[] = {1,uint32_t(ready.size())};
    assert(write(peer,header,8) == 8);
    ipc.tick(6,priv,false);
    assert(ipc.status == "Connecting");
    assert(write(peer,ready.data(),ready.size()) == ssize_t(ready.size()));
    ipc.tick(7,priv,false);
    assert(readFrame(peer,1).at("args").at("activity") == priv);
    reply(1,R"({"evt":"ERROR","nonce":"3"})");
    ipc.tick(8,priv,false);
    assert(ipc.status == "Disconnected - retrying");
    ipc.tick(9,priv,false);
    assert(ipc.status == "Disconnected - retrying");
    close(peer);
    close(server);
    unlink(addr.sun_path);
    rmdir(path);
}

int main()
{
    permissions();
    std::cout << "4096 privacy cases and UTF-8 truncation passed" << std::endl;
    localSocket();
    std::cout << "Discord IPC handshake, update, ping, privacy transition and clear passed\n";
}
