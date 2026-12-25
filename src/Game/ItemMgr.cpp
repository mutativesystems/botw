#include "Game/ItemMgr.h"
#include "Game/Actor/Player/actPlayerBase.h"
#include "Game/Actor/Player/actPlayerInfo.h"
#include "Game/AmiiboMgr.h"
#include "Game/Event/evtDemo.h"
#include "Game/IceMakerMgr.h"
#include "Game/MagneMgr.h"
#include "Game/UI/uiScreenMgr.h"
#include "Game/UI/uiUtils.h"
#include "KingSystem/AOC/aocManager.h"
#include "KingSystem/ActorSystem/actActor.h"
#include "KingSystem/ActorSystem/actActorUtil.h"
#include "KingSystem/ActorSystem/actBaseProc.h"
#include "KingSystem/ActorSystem/actTag.h"
#include "KingSystem/Framework/frmFramework.h"
#include "KingSystem/GameData/gdtCommonFlagsUtils.h"
#include "KingSystem/Graphics/gfxSystem.h"
#include "KingSystem/Sound/sndExpressionSoundCtrl.h"
#include "KingSystem/Utils/Thread/Message.h"
#include "math/seadSphere.h"
#include "prim/seadMemUtil.h"

namespace uking {

SEAD_SINGLETON_DISPOSER_IMPL(ItemMgr)

ItemMgr::ItemMgr() {
    mDelayedTargetActor = nullptr;
    mTargetActor = nullptr;

    mUnknownTimer.value = -1.0f;
    mUnknownTimer.previous_value = -1.0f;
    mUnknownTimer.rate = -1.0f;

    mCurrentItem = -1;
    mUnknownLockedBool0.value = false;
    mScopeRequested.value = false;
    mHandled.value = false;
    mUnknownLockedBool3.value = false;
    mUnknownLockedBool4.value = false;
    mPrevBombStates.fill(0);
    mBombStates.fill(0);
}

ItemMgr::~ItemMgr() {
    if (&mUnknown8 == ksys::gfx::System::instance()->getIdAnalyzerOwner()) {
        ksys::gfx::System::instance()->releaseIdAnalyzerOwner(&mUnknown8);
        mUnknown8.mIsValid = false;
    }
    mTargetActor = nullptr;
    mDelayedTargetActor = nullptr;
    mStateFlags.resetBit(7);
    mStateFlags.resetBit(8);
}

bool ItemMgr::isIdAnalyzeResultValid() {
    return mUnknown8.mIsValid;
}

ksys::act::BaseProc** ItemMgr::getSensorTarget() {
    auto* target = mUnknown8.mTargetActorPtr;
    if (target &&
        sead::MemUtil::checkFillType(static_cast<const void*>(&target), sizeof(target)) != 2)
        return mUnknown8.mTargetActorPtr;
    return nullptr;
}

ksys::act::BaseProc* ItemMgr::getRuneTargetActor() {
    updateDelayItemSelect();
    if (mStateFlags.isOnBit(8)) {
        return mDelayedTargetActor;
    }
    if (mStateFlags.isOffBit(7)) {
        return mTargetActor;
    }
    return nullptr;
}

void ItemMgr::updateDelayItemSelect() {
    constexpr int kFlagDelayActive = 7;
    constexpr int kFlagCooldownActive = 8;
    constexpr float kDelayDuration = 4.0f;

    if (mStateFlags.isOnBit(kFlagCooldownActive)) {
        mUnknownTimer.update();
        if (mUnknownTimer.value <= sead::Mathf::epsilon()) {
            mDelayedTargetActor = nullptr;
            mStateFlags.resetBit(kFlagCooldownActive);
        }
    }

    auto* rawTarget = reinterpret_cast<ksys::act::BaseProc*>(mUnknown8.mTargetActorPtr);
    mTargetActor = nullptr;
    auto* targetActorPtr = rawTarget;

    do {
        if (!targetActorPtr)
            break;
        if (sead::MemUtil::checkFillType(&targetActorPtr, sizeof(targetActorPtr)) == 2)
            break;
        if (!mUnknown8.mTargetActorPtr)
            break;

        targetActorPtr = *mUnknown8.mTargetActorPtr;
        if (!targetActorPtr)
            break;
        if (sead::MemUtil::checkFillType(&targetActorPtr, sizeof(targetActorPtr)) == 2)
            break;

        mTargetActor = targetActorPtr;
        if (!ksys::act::hasTag(static_cast<ksys::act::Actor*>(targetActorPtr),
                               ksys::act::tags::IsDelayItemSelect)) {
            break;
        }
        if (mStateFlags.isOffBit(kFlagCooldownActive) && mTargetActor != mDelayedTargetActor) {
            mUnknownTimer.reset(kDelayDuration);
            auto* delayedTarget = targetActorPtr;
            mStateFlags.setBit(kFlagDelayActive);
            mDelayedTargetActor = delayedTarget;
        }
    } while (false);

    if (mStateFlags.isOffBit(kFlagDelayActive)) {
        if (mStateFlags.isOnBit(kFlagCooldownActive))
            return;

        bool target_lost = false;
        bool target_changed = false;
        if (mTargetActor) {
            target_changed =
                (mTargetActor != mDelayedTargetActor) & (mDelayedTargetActor != nullptr);
        } else {
            target_lost = (mDelayedTargetActor != nullptr);
        }

        if (target_lost || target_changed) {
            mStateFlags.setBit(kFlagCooldownActive);
            mUnknownTimer.reset(kDelayDuration);
        }
    } else {
        mUnknownTimer.update();
        if (mUnknownTimer.value <= sead::Mathf::epsilon()) {
            if (!mTargetActor || mTargetActor != mDelayedTargetActor) {
                mTargetActor = nullptr;
                mDelayedTargetActor = nullptr;
            }
            mStateFlags.resetBit(kFlagDelayActive);
        }
    }
}

sead::BoundBox2f& ItemMgr::getIdAnalyzeResultScreenBox() {
    return mUnknown8.mScreenBoundBox;
}

sead::Sphere3f& ItemMgr::getIdAnalyzeResultSphere() {
    return mUnknown8.mWorldSphere;
}

f32 ItemMgr::getIdAnalyzeResultCoverageMaybe() {
    return mUnknown8.mVisibleRatio;
}

f32 ItemMgr::getIdAnalyzeResultDepth() {
    return mUnknown8.mDepth;
}

void ItemMgr::resetRemoteBombs() {
    mRemoteBombSlots.resetRemoteBombs();
}

void ItemMgr::updateRemoteBombs() {
    mRemoteBombSlots.updateRemoteBombs();
}

ksys::act::Actor* ItemMgr::spawnBomb(u8 slot, const sead::Matrix34f& mtx, s32 bomb_type,
                                     bool sleep_after_init) {
    return mRemoteBombSlots.spawnRemoteBomb(slot, mtx, bomb_type, sleep_after_init);
}

bool ItemMgr::detonateRemoteBomb(u8 slot) {
    return mRemoteBombSlots.detonateRemoteBomb(slot);
}

void ItemMgr::removeRemoteBomb(u8 slot) {
    mRemoteBombSlots.removeRemoteBomb(slot);
}

f32 ItemMgr::getRemoteBombDirectionAngleFromActor(u8 slot, const ksys::act::Actor& actor) {
    return mRemoteBombSlots.getRemoteBombDirectionAngle(slot, actor.getMtx().getTranslation());
}

bool ItemMgr::isRemoteBombAlive(u8 slot) {
    return mRemoteBombSlots.isRemoteBombAlive(slot);
}

bool ItemMgr::isRemoteBombRegistered(u8 slot) {
    return mRemoteBombSlots.isRemoteBombRegistered(slot);
}

bool ItemMgr::isRemoteBombExploding(u8 slot) {
    return mRemoteBombSlots.isRemoteBombExploding(slot);
}

void ItemMgr::updateRemoteBombStates(act::PlayerBase* player) {
    mBombCooldownTimers[0].update();
    mBombCooldownTimers[1].update();

    if (!player) {
        if (!act::PlayerInfo::instance())
            return;
        player = act::PlayerInfo::instance()->getPlayer();
    }
#ifdef MATCHING_HACK_NX_CLANG
    asm("" : "+r"(player));  // Prevent Clang jump-threading
#endif
    if (!player)
        return;

    for (s32 i = 0; i < 2; ++i) {
        const bool alive = mRemoteBombSlots.isRemoteBombAlive(i);
        mBombStates[i] = mRemoteBombSlots.isRemoteBombExploding(i) ? 2 : alive;
    }

    for (s32 i = 0; i < 2; ++i) {
        if (mBombStates[i] != mPrevBombStates[i] && mBombStates[i] == 2)
            mBombCooldownTimers[i].initSeconds(player->getRemoteBombParamForUpgradeLevel());
        if (mBombStates[i] == 1 &&
            mRemoteBombSlots.getRemoteBombDistance(i, player->getMtx().getTranslation()) > 100.0f) {
            mRemoteBombSlots.removeRemoteBomb(i);
        }
    }

    mPrevBombStates[0] = mBombStates[0];
    mPrevBombStates[1] = mBombStates[1];
}

void ItemMgr::initTimerDurations() {
    mBombCooldownTimers[0].setSeconds(0.0001f);
    mBombCooldownTimers[1].setSeconds(0.0001f);
}

bool ItemMgr::isBombCooldownActive(s32 slot) {
    return !mBombCooldownTimers[slot].isFinished();
}

f32 ItemMgr::getBombCooldownProgress(s32 slot) {
    return mBombCooldownTimers[slot].getProgressRate();
}

void ItemMgr::requestUseRune() {
    auto lock = sead::makeScopedLock(mUnknownLockedBool0.lock);
    mUnknownLockedBool0.value = true;
}

void ItemMgr::setScopeRequested() {
    auto lock = sead::makeScopedLock(mScopeRequested.lock);
    mScopeRequested.value = true;
}

void ItemMgr::setScopeRequested_0() {
    auto lock = sead::makeScopedLock(mScopeRequested.lock);
    mScopeRequested.value = true;
}

void ItemMgr::setRuneButtonTrigMaybe() {
    auto lock = sead::makeScopedLock(mUnknownLockedBool4.lock);
    mUnknownLockedBool4.value = true;
}

void ItemMgr::setHandled() {
    auto lock = sead::makeScopedLock(mHandled.lock);
    mHandled.value = true;
}

void ItemMgr::requestCancelScopeCameraMode() {
    auto lock = sead::makeScopedLock(mUnknownLockedBool3.lock);
    mUnknownLockedBool3.value = true;
}

void ItemMgr::cancelRuneActiveState(act::PlayerBase* player) {
    if (ksys::gdt::getFlag_ItemLockStartUp_Demo() || mStateFlags.isOffBit(4))
        return;

    if (!ksys::gdt::getFlag_ItemLockStartUp_Demo()) {
        if (mStateFlags.isOnBit(4))
            mTransitionFlags.setBit(5);
        mStateFlags.resetBit(4);
        mStateFlags.resetBit(0);
        mTransitionFlags.reset(0b111);
        mStateFlags.setBit(1);
    }

    const s32 selected_rune = mSelectedRune;
    const s32 state_maybe = mRuneStateMaybe;
    if (!player) {
        if (act::PlayerInfo::instance())
            player = act::PlayerInfo::instance()->getPlayer();
    }
    applyRuneStateChange(selected_rune, state_maybe);
    mStateFlags.setBit(6);
}

void ItemMgr::applyRuneStateChange(s32 new_rune, s32 state_maybe) {
    if (mStateFlags.isOnBit(6))
        return;

    if (mTransitionFlags.isOnBit(7) && mStateFlags.isOffBit(5)) {
        ksys::gfx::System::instance()->setScopeCameraMode(0);
        stopIdAnalyze();
    }

    if (mTransitionFlags.isOnBit(6)) {
        switch (state_maybe) {
        case 2:
            stopIdAnalyze();
            break;
        case 3:
            stopIdAnalyze();
            break;
        default:
            break;
        }
    }

    bool is_rune_aiming = mStateFlags.isOnBit(4);
    bool is_rune_aiming_changed = mTransitionFlags.isOnBit(5);
    if (!is_rune_aiming && is_rune_aiming_changed) {
        applyScopeCameraScreenState(false, mSelectedRune, false);
        switch (RuneType(mSelectedRune)) {
        case RuneType::Magnesis:
            stopIdAnalyze();
            if (auto* ctrl = ksys::snd::ExpressionSoundCtrl::instance())
                ctrl->stopMagnetgloveFilter();
            break;
        case RuneType::Stasis:
            stopIdAnalyze();
            if (auto* ctrl = ksys::snd::ExpressionSoundCtrl::instance())
                ctrl->stopStopTimerFilter();
            break;
        case RuneType::Cryonis:
            if (auto* ctrl = ksys::snd::ExpressionSoundCtrl::instance())
                ctrl->stopIceMakerFilter();
            break;
        case RuneType::Camera:
            stopIdAnalyze();
            break;
        default:
            break;
        }
    }

    is_rune_aiming = mStateFlags.isOnBit(4);
    is_rune_aiming_changed = mTransitionFlags.isOnBit(5);
    if (is_rune_aiming && is_rune_aiming_changed) {
        applyScopeCameraScreenState(true, new_rune, false);
        switch (RuneType(new_rune)) {
        case RuneType::Magnesis:
            startIdAnalyzePoint();
            if (auto* ctrl = ksys::snd::ExpressionSoundCtrl::instance())
                ctrl->startMagnetgloveFilter();
            break;
        case RuneType::Stasis:
            startIdAnalyzePoint();
            if (auto* ctrl = ksys::snd::ExpressionSoundCtrl::instance())
                ctrl->startStopTimerFilter();
            break;
        case RuneType::Cryonis:
            if (auto* ctrl = ksys::snd::ExpressionSoundCtrl::instance())
                ctrl->startIceMakerFilter();
            if (auto* ice = IceMakerMgr::instance())
                ice->recreatePreviewBlock();
            break;
        case RuneType::Camera:
            mUnknown8.mAnalyzePos = {0.0f, 0.0f};
            mUnknown8.mAnalyzeSize.x = mUnknown9.x;
            mUnknown8.mMode = ksys::gfx::IdAnalyzeResult::Mode::Area;
            mUnknown8.mAnalyzeSize.y = mUnknown9.y;
            acquireIdAnalyze();
            if (auto* unk = ksys::gfx::System::instance()->mDepthAnalyzer)
                unk->_18[5376] |= 0x20;
            break;
        case RuneType::Amiibo: {
            sead::FixedSafeString<64> guide_name;
            if (ksys::frm::isNpadStyleTag0EmptyMaybe()) {
                if (!ksys::gdt::getFlag_Guide_amiibo_f())
                    guide_name.copy("Guide_amiibo_f");
            } else {
                if (!ksys::gdt::getFlag_Guide_amiibo())
                    guide_name.copy("Guide_amiibo");
            }
            if (!guide_name.isEmpty()) {
                if (auto* amiibo = AmiiboMgr::instance(); amiibo && amiibo->isAmiiboAllowed()) {
                    uking::event::callDemo049_controlsDemo(guide_name);
                    ksys::gdt::setFlag_ItemLockStartUp_Demo(true);
                }
            }
            break;
        }
        default:
            break;
        }
    }

    if (mStateFlags.isOnBit(5)) {
        auto* widget = uking::ui::getScreenWidget(37, 1);
        if (widget && (*((u8*)widget + 256) & 2)) {
            ksys::gfx::System::instance()->setScopeCameraMode(2);
            startIdAnalyzePoint();
        }
    }
}

void ItemMgr::cancelRuneScopeState(act::PlayerBase* player) {
    if (ksys::gdt::getFlag_ItemLockStartUp_Demo() || mStateFlags.isOffBit(5))
        return;

    if (!ksys::gdt::getFlag_ItemLockStartUp_Demo()) {
        if (mStateFlags.isOnBit(5))
            mTransitionFlags.setBit(7);
        mStateFlags.resetBit(5);
    }

    const s32 selected_rune = mSelectedRune;
    const s32 state_maybe = mRuneStateMaybe;
    if (!player) {
        if (act::PlayerInfo::instance())
            player = act::PlayerInfo::instance()->getPlayer();
    }
    applyRuneStateChange(selected_rune, state_maybe);
    mStateFlags.setBit(6);
}

void ItemMgr::setCurrentItem(s32 item) {
    auto lock = sead::makeScopedLock(mCurrentItemLock);
    mCurrentItem = item;
}

s32 ItemMgr::getCurrentItem() {
    auto lock = sead::makeScopedLock(mCurrentItemLock);
    return mCurrentItem;
}

s32 ItemMgr::initRuneSelectionFromPlayerEquipItemType() {
    s32 type = ksys::gdt::getFlag_PlayerEquipItemType(false);
    if (type < 0 || type > 7)
        type = -1;

    mSelectedRune = type;
    mRuneStateMaybe = type;
    mCurrentItem = type;

    return type;
}

bool ItemMgr::checkIsSelectedRuneAndCanUse(s32 rune_type, act::PlayerBase* player) {
    if (mSelectedRune == rune_type)
        return checkCanUseRune(rune_type, player);
    return false;
}

bool ItemMgr::checkCanUseRune(s32 rune_type, act::PlayerBase* player) {
    if (!player) {
        if (!act::PlayerInfo::instance())
            return false;
        player = act::PlayerInfo::instance()->getPlayer();
    }
#ifdef MATCHING_HACK_NX_CLANG
    asm("" : "+r"(player));  // Prevent Clang jump-threading
#endif
    if (!player)
        return false;
    const auto type = RuneType(rune_type);
    if (type == RuneType::RemoteBomb0 || type == RuneType::RemoteBomb1)
        return player->checkCanUseRemoteBomb();
    if (type == RuneType::Stasis || type == RuneType::Cryonis)
        return player->checkCanUseRuneCommon();
    switch (type) {
    case RuneType::Magnesis:
        return player->checkCanUseMagnesis();
    case RuneType::Camera:
        return player->checkCanUseCamera();
    case RuneType::Motorcycle:
        return player->checkCanUseMotorcycle();
    case RuneType::Amiibo:
        return player->checkCanUseAmiibo();
    default:
        return false;
    }
}

bool ItemMgr::isSelectedRune(s32 rune_type) {
    return mSelectedRune == rune_type;
}

void ItemMgr::setIdAnalyzeArea(const sead::Vector2f& area) {
    mUnknown9 = area;
    mUnknown8.mAnalyzeSize = mUnknown9;
}

void ItemMgr::updateFromGameData(bool a2) {
    mStateFlags.makeAllZero();
    mTransitionFlags.makeAllZero();

    mUnknownLockedBool0.value = false;
    mScopeRequested.value = false;
    mHandled.value = false;
    mUnknownLockedBool3.value = false;
    mUnknownLockedBool4.value = false;

    auto type = ksys::gdt::getFlag_PlayerEquipItemType(false);
    if (type < 0 || type > 7)
        type = -1;
    mSelectedRune = type;
    mRuneStateMaybe = type;
    mCurrentItem = type;
    if (&mUnknown8 == ksys::gfx::System::instance()->getIdAnalyzerOwner()) {
        ksys::gfx::System::instance()->releaseIdAnalyzerOwner(&mUnknown8);
        mUnknown8.mIsValid = false;
    }
    mTargetActor = nullptr;
    mDelayedTargetActor = nullptr;
    mStateFlags.resetBit(7);
    mStateFlags.resetBit(8);
    ksys::gfx::System::instance()->setScopeFlag(false);
    ksys::gfx::System::instance()->setScopeCameraMode(0);
    if (auto* cam = sead::DynamicCast<ui::ScreenAppCamera>(ui::ScreenMgr::instance()->getScreen(4)))
        cam->close(-4);
    mBombCooldownTimers[0].initSeconds(0.0001f);
    mBombCooldownTimers[0].updateAndCheckEnded();
    mBombCooldownTimers[1].initSeconds(0.0001f);
    mBombCooldownTimers[1].updateAndCheckEnded();
}

void ItemMgr::applyScopeCameraScreenState(bool is_activating, s32 rune_type, bool force_close) {
    if (force_close) {
        ksys::gfx::System::instance()->setScopeFlag(false);
        ksys::gfx::System::instance()->setScopeCameraMode(0);
        if (auto* cam =
                sead::DynamicCast<ui::ScreenAppCamera>(ui::ScreenMgr::instance()->getScreen(4)))
            cam->close(-4);
        return;
    }

    if (is_activating) {
        switch (RuneType(rune_type)) {
        case RuneType::Magnesis:
            ksys::gfx::System::instance()->setScopeFlag(true);
            ksys::gfx::System::instance()->setScopeCameraMode(3);
            break;
        case RuneType::Stasis:
            ksys::gfx::System::instance()->setScopeFlag(true);
            ksys::gfx::System::instance()->setScopeCameraMode(4);
            break;
        case RuneType::Cryonis:
            ksys::gfx::System::instance()->setScopeFlag(true);
            ksys::gfx::System::instance()->setScopeCameraMode(1);
            break;
        case RuneType::Camera:
            ksys::gfx::System::instance()->setScopeCameraMode(5);
            ui::createAndLoadScreenIfNeededImpl(4, nullptr);
            if (auto* cam =
                    sead::DynamicCast<ui::ScreenAppCamera>(ui::ScreenMgr::instance()->getScreen(4)))
                cam->open(3);
            break;
        default:
            break;
        }
    } else {
        switch (RuneType(rune_type)) {
        case RuneType::Magnesis:
            ksys::gfx::System::instance()->setScopeFlag(false);
            ksys::gfx::System::instance()->setScopeCameraMode(0);
            break;
        case RuneType::Stasis:
            ksys::gfx::System::instance()->setScopeFlag(false);
            ksys::gfx::System::instance()->setScopeCameraMode(0);
            break;
        case RuneType::Cryonis:
            ksys::gfx::System::instance()->setScopeFlag(false);
            ksys::gfx::System::instance()->setScopeCameraMode(0);
            break;
        case RuneType::Camera:
            ksys::gfx::System::instance()->setScopeCameraMode(0);
            if (auto* cam =
                    sead::DynamicCast<ui::ScreenAppCamera>(ui::ScreenMgr::instance()->getScreen(4)))
                cam->close(-1);
            break;
        case RuneType::Motorcycle:
            ksys::gfx::System::instance()->setScopeFlag(false);
            ksys::gfx::System::instance()->setScopeCameraMode(0);
            break;
        case RuneType::Amiibo:
            ksys::gfx::System::instance()->setScopeFlag(false);
            ksys::gfx::System::instance()->setScopeCameraMode(0);
            break;
        default:
            break;
        }
    }
}

void ItemMgr::updateSelectedRune(act::PlayerBase* player) {
    if (!uking::event::eventMgrHasActiveEvent() && ksys::gdt::getFlag_ItemLockStartUp_Demo(false))
        ksys::gdt::setFlag_ItemLockStartUp_Demo(false, false);

    updateRemoteBombStates(player);

    if (!uking::act::PlayerInfo::isUsingSwitchControlsMaybe()) {
        mStateFlags.makeAllZero();
        mTransitionFlags.makeAllZero();
        mUnknownLockedBool0.value = false;
        mScopeRequested.value = false;
        mHandled.value = false;
        mUnknownLockedBool3.value = false;
        mSelectedRune = -1;
        mRuneStateMaybe = -1;
        mCurrentItem = -1;
        if (&mUnknown8 == ksys::gfx::System::instance()->getIdAnalyzerOwner()) {
            ksys::gfx::System::instance()->releaseIdAnalyzerOwner(&mUnknown8);
            mUnknown8.mIsValid = false;
        }
        mTargetActor = nullptr;
        mDelayedTargetActor = nullptr;
        mStateFlags.resetBit(7);
        mStateFlags.resetBit(8);
        return;
    }

    if (mStateFlags.isOnBit(4) && mSelectedRune == 2 && MagneMgr::instance() &&
        MagneMgr::instance()->isMagneGrabbing()) {
        if (!ksys::gdt::getFlag_ItemLockStartUp_Demo(false))
            exitBit4State();
        applyRuneStateChange(mSelectedRune, mRuneStateMaybe);
    }

    if (mStateFlags.isOffBit(6))
        mTransitionFlags.makeAllZero();

    // TODO: maybe scoped lock + early return?
    mHandled.lock.lock();
    mUnknownLockedBool3.lock.lock();
    if (mHandled.value || mUnknownLockedBool3.value) {
        if (mHandled.value) {
            mHandled.value = false;
            if (mStateFlags.isOnBit(4) && !ksys::gdt::getFlag_ItemLockStartUp_Demo(false))
                exitBit4State();
        }
        if (mUnknownLockedBool3.value) {
            mUnknownLockedBool3.value = false;
            if (mStateFlags.isOnBit(5) && !ksys::gdt::getFlag_ItemLockStartUp_Demo(false))
                exitBit5State();
        }
        applyRuneStateChange(mSelectedRune, mRuneStateMaybe);
        mUnknownLockedBool3.lock.unlock();
        mHandled.lock.unlock();
    } else {
        mUnknownLockedBool3.lock.unlock();
        mHandled.lock.unlock();

        auto lock = sead::makeScopedLock(mCurrentItemLock);
        auto currentItem = mCurrentItem;
        if (currentItem != mSelectedRune)
            mTransitionFlags.setBit(6);
        if (mTransitionFlags.isOnBit(6)) {
            if (mStateFlags.isOnBit(4) && !ksys::gdt::getFlag_ItemLockStartUp_Demo(false))
                exitBit4State();
            applyRuneStateChange(currentItem, mSelectedRune);
            auto prevRune = mSelectedRune;
            mSelectedRune = currentItem;
            mRuneStateMaybe = prevRune;
            ksys::gdt::setFlag_PlayerEquipItemType(currentItem, false);
        }
    }
}

void ItemMgr::resetEquippedRuneGameDataFlag() {
    if (!ksys::gdt::getFlag_AmiiboItemOnOff(false) &&
        ksys::gdt::getFlag_PlayerEquipItemType(false) == 7) {
        for (s32 i = 0; i <= 6; ++i) {
            if (ui::checkIsGetRune(i, false)) {
                ksys::gdt::setFlag_PlayerEquipItemType(i, false);
                break;
            }
        }
    }

    if ((!ksys::aoc::Manager::instance()->hasAoc3() ||
         !ksys::gdt::getFlag_IsGet_Obj_Motorcycle(false)) &&
        ksys::gdt::getFlag_PlayerEquipItemType(false) == 6) {
        for (s32 i = 0; i <= 5; ++i) {
            if (ui::checkIsGetRune(i, false)) {
                ksys::gdt::setFlag_PlayerEquipItemType(i, false);
                break;
            }
        }
    }
}

int ItemMgr::handleMessage(const ksys::Message& message) {
    return 1;
}

}  // namespace uking