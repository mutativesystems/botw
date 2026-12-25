#pragma once

#include <nn/os.h>

#include <basis/seadTypes.h>
#include <heap/seadDisposer.h>
#include <hostio/seadHostIONode.h>
#include <math/seadMatrix.h>
#include <mc/seadJobQueue.h>
#include <prim/seadSafeString.h>
#include <time/seadTickSpan.h>
#include <time/seadTickTime.h>
#include "Game/Actor/Player/actPlayerBase.h"
#include "Game/Actor/actMessageSender.h"
#include "Game/UI/uiDurationTimer.h"
#include "KingSystem/ActorSystem/actBaseProc.h"
#include "KingSystem/ActorSystem/actBaseProcLink.h"
#include "KingSystem/Graphics/gfxSystem.h"
#include "KingSystem/System/Timer.h"
#include "KingSystem/Utils/Thread/ActorMessageTransceiver.h"
#include "KingSystem/Utils/Thread/Message.h"
#include "math/seadSphere.h"
#include "prim/seadBitFlag.h"
#include "thread/seadCriticalSection.h"

namespace uking {

// FIXME: unknown 8-byte base with only a virtual dtor
// seen on ItemMgr, IceMakerMgr, AmiiboMgr, AreaLocationMgr, and PlayerCarryBoxMgr
class UnknownMgrBase {
public:
    virtual ~UnknownMgrBase() = default;
};

class ItemMgr : public ksys::ActorMessageTransceiver::IHandler, public UnknownMgrBase {
    ItemMgr();
    ~ItemMgr() override;

    SEAD_SINGLETON_DISPOSER(ItemMgr)

public:
    enum class RuneType : s32 {
        RemoteBomb0 = 0,
        RemoteBomb1 = 1,
        Magnesis = 2,
        Stasis = 3,
        Cryonis = 4,
        Camera = 5,
        Motorcycle = 6,
        Amiibo = 7,
    };

    struct LockedBool {
        sead::CriticalSection lock;
        bool value{false};
    };

    class RemoteBombSlots : public ksys::MessageTransceiverTxOnly::IHandler {
    public:
        struct RemoteBombSlot {
            ksys::act::BaseProcLink mBombLink;
            ksys::act::BaseProcLink mAttachedActorLink;
            sead::BitFlag8 mFlags;
        };

        class MessageSenderBombRegister : public uking::act::MessageSender {
            friend class RemoteBombSlots;

        public:
            MessageSenderBombRegister(ksys::MessageTransceiverBase* transceiver,
                                           const ksys::MessageType& type)
                : MessageSender(transceiver, type) {}

            void* getUserData() override { return static_cast<void*>(&mUserData); }

        private:
            ItemMgr::RemoteBombSlots* mUserData{nullptr};
        };

        class MessageSenderDetonateSwallowedBomb : public uking::act::MessageSender {
        public:
            MessageSenderDetonateSwallowedBomb(ksys::MessageTransceiverBase* transceiver,
                                               const ksys::MessageType& type)
                : MessageSender(transceiver, type) {}

            void* getUserData() override { return &mLink; }

            ksys::act::BaseProcLink mLink;
            sead::JobQueueLock mLock;
        };

        RemoteBombSlots();
        ~RemoteBombSlots() override;

        void resetRemoteBombs();
        void updateRemoteBombs();
        bool isRemoteBombAlive(s32 slot);
        bool detonateRemoteBomb(s32 slot);
        void removeRemoteBomb(s32 slot);
        ksys::act::Actor* spawnRemoteBomb(s32 slot, const sead::Matrix34f& mtx, s32 bomb_type,
                                          bool sleep_after_init);
        f32 getRemoteBombDistance(s32 slot, const sead::Vector3f& pos);
        f32 getRemoteBombDirectionAngle(s32 slot, const sead::Vector3f& pos);
        void setRemoteBombStateBit(ksys::act::BaseProc* proc, s32 bit, bool value);
        void attachRemoteBombToActor(ksys::act::BaseProc* bomb,
                                     const ksys::act::BaseProcLink& link);
        void detachRemoteBomb(ksys::act::BaseProc* bomb);

        bool isRemoteBombRegistered(u8 slot) {
            return isRemoteBombAlive(slot) && mSlots[slot].mFlags.isOnBit(0);
        }

        bool isRemoteBombExploding(u8 slot) {
            return isRemoteBombAlive(slot) && mSlots[slot].mFlags.isOnBit(3);
        }

        void handleAck(const ksys::MessageAck& ack) override;

    private:
        sead::SafeArray<RemoteBombSlot, 3> mSlots;

        ksys::MessageTransceiverTxOnly mMessageTransceiver{*this};

        MessageSenderBombRegister mUnknown2{&mMessageTransceiver,
                                                 ksys::MessageType(0x0800003C)};
        MessageSenderDetonateSwallowedBomb mUnknown3{&mMessageTransceiver,
                                                     ksys::MessageType(0x08000042)};
    };

    bool isIdAnalyzeResultValid();

    ksys::act::BaseProc** getSensorTarget();
    ksys::act::BaseProc* getRuneTargetActor();
    void updateDelayItemSelect();

    sead::BoundBox2f& getIdAnalyzeResultScreenBox();
    sead::Sphere3f& getIdAnalyzeResultSphere();
    f32 getIdAnalyzeResultCoverageMaybe();
    f32 getIdAnalyzeResultDepth();

    void resetRemoteBombs();
    void updateRemoteBombs();
    ksys::act::Actor* spawnBomb(u8 slot, const sead::Matrix34f& mtx, s32 bomb_type,
                                bool sleep_after_init);
    bool detonateRemoteBomb(u8 slot);
    void removeRemoteBomb(u8 slot);

    f32 getRemoteBombDirectionAngleFromActor(u8 slot, const ksys::act::Actor& actor);

    bool isRemoteBombAlive(u8 slot);
    bool isRemoteBombRegistered(u8 slot);
    bool isRemoteBombExploding(u8 slot);
    void updateRemoteBombStates(act::PlayerBase* player);

    void initTimerDurations();
    bool isBombCooldownActive(s32 slot);
    f32 getBombCooldownProgress(s32 slot);

    void requestUseRune();
    void setScopeRequested();
    void setScopeRequested_0();
    void setRuneButtonTrigMaybe();
    void setHandled();
    void requestCancelScopeCameraMode();

    void cancelRuneActiveState(act::PlayerBase* player);
    void applyRuneStateChange(s32 new_rune, s32 state_maybe);
    void cancelRuneScopeState(act::PlayerBase* player);

    void setCurrentItem(s32 item);
    s32 getCurrentItem();

    s32 initRuneSelectionFromPlayerEquipItemType();

    bool checkCanUseRune(s32 rune_type, act::PlayerBase* player);
    bool checkIsSelectedRuneAndCanUse(s32 rune_type, act::PlayerBase* player);
    bool isSelectedRune(s32 rune_type);
    
    void setIdAnalyzeArea(const sead::Vector2f& area);
    void updateFromGameData(bool a2);

    void applyScopeCameraScreenState(bool is_activating, s32 rune_type, bool force_close);
    
    void updateSelectedRune(act::PlayerBase* player);

    // TODO: these two are stubs, blocked by Actor & PlayerBase stuff
    void updateForPlayer(act::PlayerBase* player);
    bool canPlayerUseTelescope(act::PlayerBase* player);

    static void resetEquippedRuneGameDataFlag();

    int handleMessage(const ksys::Message& message) override;

private:
    void acquireIdAnalyze() {
        if (!ksys::gfx::System::instance()->getIdAnalyzerOwner())
            ksys::gfx::System::instance()->acquireIdAnalyzerOwner(&mUnknown8);
    }

    void startIdAnalyzePoint() {
        mUnknown8.mAnalyzePos = {0.5f, 0.5f};
        mUnknown8.mMode = ksys::gfx::IdAnalyzeResult::Mode::Point;
        acquireIdAnalyze();
    }

    void stopIdAnalyze() {
        if (&mUnknown8 == ksys::gfx::System::instance()->getIdAnalyzerOwner()) {
            ksys::gfx::System::instance()->releaseIdAnalyzerOwner(&mUnknown8);
            mUnknown8.mIsValid = false;
        }
        mDelayedTargetActor = nullptr;
        mTargetActor = nullptr;
        mStateFlags.resetBit(7);
        mStateFlags.resetBit(8);
    }

    void exitBit4State() {
        if (mStateFlags.isOnBit(4))
            mTransitionFlags.setBit(5);
        mStateFlags.resetBit(4);
        mStateFlags.resetBit(0);
        mTransitionFlags.reset(0b111);
        mStateFlags.setBit(1);
    }

    void exitBit5State() {
        if (mStateFlags.isOnBit(5))
            mTransitionFlags.setBit(7);
        mStateFlags.resetBit(5);
    }

    ksys::ActorMessageTransceiver mMessageTransceiver{*this};

    sead::BitFlag32 mStateFlags{0};
    sead::BitFlag32 mTransitionFlags{0};

    LockedBool mUnknownLockedBool0;
    LockedBool mScopeRequested;
    LockedBool mHandled;
    LockedBool mUnknownLockedBool3;
    LockedBool mUnknownLockedBool4;

    sead::CriticalSection mCurrentItemLock;
    s32 mCurrentItem{0};

    u32 _244;

    s32 mSelectedRune{-1};
    s32 mRuneStateMaybe{-1};

    ksys::gfx::IdAnalyzeResult mUnknown8;

    sead::Vector2f mUnknown9{0.0f, 0.0f};

    RemoteBombSlots mRemoteBombSlots;

    sead::SafeArray<ui::DurationTimer, 2> mBombCooldownTimers{};

    sead::SafeArray<s32, 2> mBombStates{};
    sead::SafeArray<s32, 2> mPrevBombStates{};

    ksys::act::BaseProc* mDelayedTargetActor;
    ksys::act::BaseProc* mTargetActor;

    ksys::Timer mUnknownTimer;
};
KSYS_CHECK_SIZE_NX150(ItemMgr::RemoteBombSlots, 0x120);
KSYS_CHECK_SIZE_NX150(ItemMgr, 0x428);

}  // namespace uking
