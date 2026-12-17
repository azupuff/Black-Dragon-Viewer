#include "llviewerprecompiledheaders.h"
#include "bddiscordipc.h"
#include "bddiscordcard.h"
#include "llagent.h"
#include "llappviewer.h"
#include "llavatarnamecache.h"
#include "llbutton.h"
#include "llcheckboxctrl.h"
#include "llfloaterpreference.h"
#include "llfloaterreg.h"
#include "llparcel.h"
#include "llregionflags.h"
#include "llstartup.h"
#include "llsdutil.h"
#include "lltextbox.h"
#include "lltoolmgr.h"
#include "lluri.h"
#include "llviewercontrol.h"
#include "llviewerparcelmgr.h"
#include "llviewerregion.h"

namespace
{
BDDiscordIPC ipc;
const char* setting = "BDDiscordPresence";
const char* fields[] = {"enabled","activity","timer","download","username","display",
                        "region","parcel","coords","visit","protect"};
time_t started = 0;

bool online()
{
    return !gDisconnected && LLStartUp::getStartupState() == STATE_STARTED && !LLAppViewer::instance()->logoutRequestSent();
}

std::string action()
{
    if (gAgent.getAFK()) return "Away";
    if (LLFloaterReg::instanceVisible("snapshot") || LLFloaterReg::instanceVisible("simple_snapshot")) return "Taking photos";
    if (LLFloaterReg::instanceVisible("poser") || LLFloaterReg::instanceVisible("poser_creator")) return "Posing";
    if (LLToolMgr::getInstance()->inBuildMode()) return "Building";
    if (LLFloaterReg::instanceVisible("appearance")) return "Styling an avatar";
    return gAgent.getFlying() ? "Flying" : "Exploring";
}

bd_discord::Card preview(const LLSD& prefs)
{
    if (!online()) return {};
    bd_discord::Context ctx;
    ctx.started = started;
    auto show = [&](const char* key) {
        return prefs[key].asBoolean() || (std::string_view(key) == "protect" && !prefs.has(key));
    };
    if (show("activity")) ctx.activity = action();
    LLAvatarName avatar;
    if ((show("display") || show("username")) && LLAvatarNameCache::get(gAgent.getID(), &avatar))
    {
        auto display = avatar.getDisplayName(true);
        auto account = avatar.getAccountName();
        std::string lower = display;
        LLStringUtil::toLower(lower);
        std::replace(lower.begin(),lower.end(),' ','.');
        std::string normalized = account;
        LLStringUtil::toLower(normalized);
        if (show("display") && !avatar.isDisplayNameDefault() && !normalized.empty()
            && lower != normalized && lower != normalized + ".resident")
            ctx.display = display;
        ctx.username = account;
    }
    auto region = gAgent.getRegion();
    auto mgr = LLViewerParcelMgr::getInstance();
    auto land = mgr->getAgentParcel();
    if (region && land && land->getLocalID() > 0 && !region->getName().empty()
        && gAgent.getTeleportState() == LLAgent::TELEPORT_NONE
        && (show("region") || show("parcel"))
        && land->getRegionID() == region->getRegionID()
        && mgr->inAgentParcel(gAgent.getPositionGlobal()))
    {
        ctx.current = true;
        ctx.restricted = !land->getSeeAVs() || !region->getRegionFlag(REGION_FLAGS_EXTERNALLY_VISIBLE)
            || land->getParcelFlag(PF_USE_ACCESS_GROUP | PF_USE_ACCESS_LIST | PF_USE_PASS_LIST);
        ctx.parcel = land->getName();
        ctx.region = region->getName();
        ctx.escapedRegion = LLURI::escape(ctx.region);
        auto p = gAgent.getPositionAgent();
        ctx.xyz = llformat("%d/%d/%d",llfloor(p[0]),llfloor(p[1]),llfloor(p[2]));
    }
    return bd_discord::filter(ctx,show);
}

class DiscordPanel final : public LLPanelPreference
{
    LLUUID owner;
    LLFrameTimer refresh;
    LLSD previous;
    LLSD draft() const
    {
        LLSD prefs;
        for (auto key : fields) prefs[key] = getChild<LLCheckBoxCtrl>(std::string("discord_") + key)->get();
        return prefs;
    }
    void load(LLSD prefs)
    {
        if (!prefs.has("protect")) prefs["protect"] = true;
        for (auto key : fields) getChild<LLCheckBoxCtrl>(std::string("discord_") + key)->set(prefs[key].asBoolean());
    }
public:
    bool postBuild() override
    {
        getChild<LLCheckBoxCtrl>("discord_region")->setCommitCallback([this](LLUICtrl*, const LLSD&) {
            if (!getChild<LLCheckBoxCtrl>("discord_region")->get())
            {
                getChild<LLCheckBoxCtrl>("discord_coords")->set(false);
                getChild<LLCheckBoxCtrl>("discord_visit")->set(false);
            }
        });
        getChild<LLCheckBoxCtrl>("discord_coords")->setCommitCallback([this](LLUICtrl*, const LLSD&) {
            if (!getChild<LLCheckBoxCtrl>("discord_coords")->get())
                getChild<LLCheckBoxCtrl>("discord_visit")->set(false);
        });
        for (auto preset : {"Private","Balanced","Social"})
            getChild<LLButton>(std::string("discord_") + preset)->setClickedCallback([this,preset](LLUICtrl*, const LLSD&) {
                LLSD prefs;
                prefs["enabled"] = draft()["enabled"];
                prefs["activity"] = prefs["timer"] = std::string(preset) != "Private";
                prefs["download"] = std::string(preset) == "Social";
                load(prefs);
            });
        cancel();
        return true;
    }
    void cancel() override
    {
        owner = online() ? gAgent.getID() : LLUUID::null;
        previous = LLSD();
        load(online() ? gSavedPerAccountSettings.getLLSD(setting) : LLSD());
    }
    void apply() override
    {
        if (!online() || owner != gAgent.getID()) return;
        auto prefs = draft();
        auto saved = gSavedPerAccountSettings.getLLSD(setting);
        if (llsd_equals(saved,prefs)) return;
        gSavedPerAccountSettings.setLLSD(setting,prefs);
        ipc.stop();
    }
    void draw() override
    {
        if (owner != (online() ? gAgent.getID() : LLUUID::null)) cancel();
        auto prefs = draft();
        if (refresh.getElapsedTimeF32() < .25f && llsd_equals(previous,prefs))
        {
            LLPanel::draw();
            return;
        }
        previous = prefs;
        refresh.reset();
        auto card = preview(prefs);
        bool region = prefs["region"].asBoolean();
        getChild<LLCheckBoxCtrl>("discord_coords")->setEnabled(region);
        getChild<LLCheckBoxCtrl>("discord_visit")->setEnabled(region && prefs["coords"].asBoolean());
        getChild<LLView>("discord_options")->setEnabled(online());
        getChild<LLTextBox>("discord_status")->setValue(online() ? ipc.status : "Sign in to configure");
        std::string line = card.details;
        if (card.payload.contains("timestamps"))
        {
            int t = int(time(nullptr)-started);
            line += llformat("    %02d:%02d:%02d elapsed",t/3600,t/60%60,t%60);
        }
        getChild<LLTextBox>("discord_details")->setValue(line);
        getChild<LLTextBox>("discord_state")->setValue(card.state);
        getChild<LLTextBox>("discord_state")->setToolTip(card.state);
        bool hidden = (region || prefs["parcel"].asBoolean()) && !card.hasLocation;
        getChild<LLTextBox>("discord_badge")->setValue(hidden ? "PREVIEW / LOCATION HIDDEN" : "LIVE PREVIEW");
        getChild<LLTextBox>("discord_links")->setValue(card.links);
        LLPanel::draw();
    }
};
LLPanelInjector<DiscordPanel> discordPanel("panel_preference_discord");
}

void bdDiscordUpdate(bool shutdown)
{
    static LLFrameTimer timer;
    if (shutdown || !online())
    {
        if (started) ipc.stop();
        started = 0;
        return;
    }
    if (!started) started = time(nullptr);
    if (timer.getElapsedTimeF32() < .5f) return;
    timer.reset();
    auto prefs = gSavedPerAccountSettings.getLLSD(setting);
    if (!prefs["enabled"].asBoolean())
    {
        if (ipc.status != "Off") ipc.stop();
        return;
    }
    auto card = preview(prefs);
    ipc.tick(LLFrameTimer::getTotalSeconds(),card.payload,card.hasLocation);
}
