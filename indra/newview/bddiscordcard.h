#pragma once
#include <boost/json.hpp>
#include <ctime>

// Keep raw viewer data out of the transport. Both UI and IPC consume this card.
namespace bd_discord
{
struct Context
{
    std::string activity, display, username, region, parcel, xyz, escapedRegion;
    bool current = false, restricted = true;
    time_t started = 0;
};

struct Card
{
    bool hasLocation = false;
    std::string details = "Second Life", state, links;
    boost::json::object payload;
    void add(const std::string& value)
    {
        if (!value.empty()) state += (state.empty() ? "" : " | ") + value;
    }
};

template<class Permission>
Card filter(const Context& ctx, Permission show)
{
    Card card;
    if (show("activity")) card.details = ctx.activity + " in Second Life";
    if (show("display")) card.add(ctx.display);
    if (show("username") && !ctx.username.empty()) card.add("@"+ctx.username);
    boost::json::array buttons;
    if (ctx.current && (!ctx.restricted || !show("protect")))
    {
        card.hasLocation = show("region") || show("parcel");
        if (show("parcel")) card.add(ctx.parcel);
        if (show("region"))
        {
            card.add(ctx.region);
            if (show("coords"))
            {
                const auto& xyz = ctx.xyz;
                card.add(xyz);
                if (show("visit") && card.state.size() <= 128)
                {
                    buttons.emplace_back(boost::json::object{{"label","Visit Location"},
                        {"url","https://maps.secondlife.com/secondlife/"+ctx.escapedRegion+"/"+xyz}});
                    card.links = "Visit Location";
                }
            }
        }
    }
    if (show("download"))
    {
        buttons.emplace_back(boost::json::object{{"label","Download Viewer"},
            {"url","https://github.com/azupuff/Black-Dragon-Viewer/releases"}});
        if (!card.links.empty()) card.links += "   /   ";
        card.links += "Download Viewer";
    }
    auto& out = card.payload;
    out["details"] = card.details;
    out["assets"] = boost::json::object{{"large_image","black_dragon"},{"large_text","Black Dragon for macOS"}};
    while (card.state.size() > 128)
    {
        size_t pos = card.state.size()-1;
        while (pos && (card.state[pos] & 0xc0) == 0x80) --pos;
        card.state.resize(pos);
    }
    if (card.state.size() == 1) card.state = "[" + card.state + "]";
    if (!card.state.empty()) out["state"] = card.state;
    if (!buttons.empty()) out["buttons"] = buttons;
    if (show("timer") && ctx.started) out["timestamps"] = boost::json::object{{"start",ctx.started}};
    return card;
}

}
