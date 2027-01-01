// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "bdvoiceaudio.h"
#include "llagent.h"
#include "llappviewer.h"
#include "llbutton.h"
#include "llcombobox.h"
#include "llcheckboxctrl.h"
#include "llfloaterpreference.h"
#include "llnotificationsutil.h"
#include "llprogressbar.h"
#include "llstartup.h"
#include "lltextbox.h"
#include "llviewercontrol.h"
#include "llviewerparcelmgr.h"
#include "llvoiceclient.h"
#include "llvoicechannel.h"
#include "llvoicewebrtc.h"

namespace
{
using namespace BDVoiceAudio;
class VoicePanel;
VoicePanel* panel = nullptr;

bool online()
{
    return !gDisconnected && LLStartUp::getStartupState() == STATE_STARTED &&
        !LLAppViewer::instance()->logoutRequestSent() && gAgent.getRegion();
}
void mute()
{
    if (LLVoiceClient::instanceExists() && LLVoiceClient::getInstance()->getUserPTTState())
        LLVoiceClient::getInstance()->setUserPTTState(false);
}
bool testing(Phase phase)
{
    return phase==Phase::Recording || phase==Phase::Recorded || phase==Phase::Playing || phase==Phase::Reviewed;
}
std::string connection(bool& retry)
{
    retry=false;
    if (!online()) return "Sign in to connect";
    if (!LLVoiceClient::getInstance()->voiceEnabled()) return "Disabled in Sound & Media";
    auto* channel=LLVoiceChannel::getCurrentVoiceChannel();
    if (!channel || !channel->getSessionID().isNull() || !LLWebRTCVoiceClient::getInstance()->inProximalChannel())
        return "Outside nearby voice";
    if (!LLViewerParcelMgr::getInstance()->allowAgentVoice()) return "Unavailable here";
    retry=true;
    return gAgent.isVoiceConnected() ? "Connected" : "Waiting for nearby voice";
}

class VoicePanel final : public LLPanelPreference
{
    LLComboBox *input{}, *output{};
    LLCheckBoxCtrl* showAll{};
    LLTimer refresh, retryTimer;
    std::string source, destination;
    std::vector<Device> inputs, outputs;
    bool reload=true, pending=false, retrying=false;

    static void fill(LLComboBox* box, const std::vector<Device>& list, const std::string& uid,
                     const std::string& prompt)
    {
        box->removeall();
        box->add(prompt, LLSD(""), ADD_BOTTOM);
        for (const auto& item: list) box->add(item.label, LLSD(item.uid), ADD_BOTTOM);
        if (!box->setSelectedByValue(LLSD(uid),true))
        {
            box->add("Unavailable – select a device", LLSD(uid), ADD_BOTTOM);
            box->setSelectedByValue(LLSD(uid),true);
        }
    }
    static bool present(const std::vector<Device>& list, const std::string& uid)
    {
        return std::any_of(list.begin(),list.end(),[&](const Device& d){return uid==d.uid;});
    }
public:
    bool awaitingSave() const { return pending; }
    ~VoicePanel() override { if (panel==this) panel=nullptr; }
    bool postBuild() override
    {
        panel=this;
        input=getChild<LLComboBox>("safe_input");
        output=getChild<LLComboBox>("test_output");
        showAll=getChild<LLCheckBoxCtrl>("show_all");
        showAll->setCommitCallback([this](LLUICtrl*,const LLSD&){
            mute();
            lock();
            source.clear();
            reload=true;
        });
        input->setCommitCallback([this](LLUICtrl*,const LLSD&){
            mute();
            lock();
            source=input->getValue().asString();
        });
        output->setCommitCallback([this](LLUICtrl*,const LLSD&){
            if (status().phase==Phase::Playing) lock();
            destination=output->getValue().asString();
        });
        getChild<LLButton>("record")->setClickedCallback([this](LLUICtrl*,const LLSD&){
            mute();
            if (present(inputs,source)) record(source);
        });
        getChild<LLButton>("listen")->setClickedCallback([this](LLUICtrl*,const LLSD&){
            listen(destination);
        });
        getChild<LLButton>("approve")->setClickedCallback([this](LLUICtrl*,const LLSD&){
            pending=approve(source);
        });
        getChild<LLButton>("lock_mic")->setClickedCallback([](LLUICtrl*,const LLSD&){
            mute();
            lock();
        });
        getChild<LLButton>("reconnect")->setClickedCallback([this](LLUICtrl*,const LLSD&){
            bool allowed;
            connection(allowed);
            if (!allowed) return;
            mute();
            LLWebRTCVoiceClient::getInstance()->reconnectNearby();
            retryTimer.reset();
            retrying=true;
        });
        cancel();
        return true;
    }
    void cancel() override
    {
        if (pending || testing(status().phase)) { mute(); lock(); }
        pending=false;
        source=gSavedSettings.getString("BDVoiceInputUID");
        destination=gSavedSettings.getString("BDVoicePreviewUID");
        reload=true;
    }
    void apply() override
    {
        gSavedSettings.setString("BDVoiceInputUID",source);
        gSavedSettings.setString("BDVoicePreviewUID",destination);
        pending=false;
    }
    void draw() override
    {
        mute();
        if (reload || refresh.getElapsedTimeF32()>1.f)
        {
            auto in=devices(true), out=devices(false);
            if (!showAll->get())
                std::erase_if(in,[](const Device& d){return !d.isVirtual;});
            if (reload || in!=inputs) fill(input,in,source,"Choose a specific input");
            if (reload || out!=outputs) fill(output,out,destination,"Choose headphones or speakers");
            inputs=std::move(in);
            outputs=std::move(out);
            refresh.reset();
            reload=false;
        }
        auto state=status();
        bool recording=state.phase==Phase::Recording, playing=state.phase==Phase::Playing;
        bool ready=state.phase==Phase::Recorded || state.phase==Phase::Reviewed;
        bool retry;
        getChild<LLTextBox>("connection")->setValue(connection(retry));
        getChildView("reconnect")->setEnabled(retry && (!retrying || retryTimer.getElapsedTimeF32()>10.f));
        getChildView("record")->setEnabled(!recording && !playing && present(inputs,source));
        getChildView("listen")->setEnabled(ready && present(outputs,destination) && destination!=source);
        getChildView("approve")->setEnabled(state.phase==Phase::Reviewed);
        if (state.phase!=Phase::Armed) pending=false;
        getChild<LLTextBox>("mic_status")->setValue(pending ?
            "Approved. Click OK to save and enable Speak for this session." : state.message);
        getChild<LLProgressBar>("signal")->setValue(100.f*sqrtf(llmin(state.peak,1.f)));
        getChild<LLTextBox>("elapsed")->setValue(llformat("%.1f / 5 s",state.seconds));
        LLPanel::draw();
    }
};
LLPanelInjector<VoicePanel> voicePanel("panel_preference_voice_safety");
}

bool bdVoiceSetupVisible()
{
    return panel && panel->isInVisibleChain();
}
bool bdVoiceBlocksSpeech()
{
    return bdVoiceSetupVisible() || (panel && panel->awaitingSave());
}
void bdVoiceUpdate(bool shutdown)
{
    using namespace BDVoiceAudio;
    if (shutdown) return lock();
    auto before=status().phase;
    if (before==Phase::Locked) return;
    poll();
    if (testing(before) && !bdVoiceSetupVisible()) lock();
    if (before==Phase::Live)
    {
        if (status().phase!=Phase::Live)
        {
            mute();
            LLSD args;
            args["MESSAGE"]=status().message+" Open Preferences > Voice Safety.";
            LLNotificationsUtil::add("SystemMessage",args);
        }
        else if (!online() || !LLAgent::isActionAllowed("speak") ||
                 !LLVoiceClient::getInstance()->voiceEnabled()) mute();
    }
}
