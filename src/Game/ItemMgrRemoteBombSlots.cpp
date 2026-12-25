#include <prim/seadScopedLock.h>
#include "Game/Actor/Damage/actDamageInfoMgr.h"
#include "Game/ActorHeapUtil.h"
#include "Game/ItemMgr.h"
#include "KingSystem/ActorSystem/AI/aiRootAi.h"
#include "KingSystem/ActorSystem/actActor.h"
#include "KingSystem/ActorSystem/actActorCreator.h"
#include "KingSystem/ActorSystem/actActorLinkConstDataAccess.h"
#include "KingSystem/GameData/gdtCommonFlagsUtils.h"
#include "KingSystem/Utils/Thread/MessageAck.h"
#include "math/seadMathCalcCommon.h"

namespace {
KSYS_ALWAYS_INLINE inline bool isBombAlive(ksys::act::BaseProcLink& link) {
    if (!link.hasProc())
        return false;
    ksys::act::ActorLinkConstDataAccess acc;
    ksys::act::acquireActor(&link, &acc);
    return !acc.hasFadeoutDeleteType();
}

KSYS_ALWAYS_INLINE inline const ksys::MesTransceiverId*
getMessageTransceiverId(ksys::act::BaseProcLink& link) {
    ksys::act::ActorLinkConstDataAccess acc;
    ksys::act::acquireActor(&link, &acc);
    return acc.getMessageTransceiverId();
}
}  // namespace

namespace uking {

ItemMgr::RemoteBombSlots::RemoteBombSlots() {}
ItemMgr::RemoteBombSlots::~RemoteBombSlots() {}

void ItemMgr::RemoteBombSlots::resetRemoteBombs() {
    mSlots[0].mBombLink.reset();
    mSlots[0].mFlags = 0;

    mSlots[1].mBombLink.reset();
    mSlots[1].mFlags = 0;

    mSlots[2].mBombLink.reset();
    mSlots[2].mFlags = 0;

    mUnknown2.mUserData = this;
}

void ItemMgr::RemoteBombSlots::updateRemoteBombs() {
    for (s32 i = 0; i < 3; ++i) {
        auto& slot = mSlots[i];
        if (!slot.mFlags.isOnBit(1) && isBombAlive(slot.mBombLink)) {
            mUnknown2.sendMessageToProcLink(&slot.mBombLink, true);
        } else if (!isBombAlive(slot.mBombLink)) {
            slot.mFlags.makeAllZero();
            slot.mBombLink.reset();
        }

        if (slot.mFlags.isOnBit(2) && isBombAlive(slot.mBombLink)) {
            detonateRemoteBomb(i);
            continue;
        }

        ksys::act::ActorLinkConstDataAccess acc;
        ksys::act::acquireActor(&slot.mBombLink, &acc);
        if (acc.isStateSleep()) {
            if (slot.mAttachedActorLink.hasProc()) {
                sead::Matrix34f mtx;
                ksys::act::ActorLinkConstDataAccess attached_acc;
                ksys::act::acquireActor(&slot.mAttachedActorLink, &attached_acc);
                mtx = attached_acc.getActorMtx();
                acc.setSleepingActorMtx(mtx);
            } else if (slot.mFlags.isOnBit(4)) {
                removeRemoteBomb(i);
            }
        }
    }
}

bool ItemMgr::RemoteBombSlots::detonateRemoteBomb(s32 slot) {
    auto& bomb_slot = mSlots[slot];
    if (!isBombAlive(bomb_slot.mBombLink))
        return false;

    bomb_slot.mFlags.setBit(2);

    ksys::act::ActorLinkConstDataAccess acc;
    ksys::act::acquireActor(&bomb_slot.mBombLink, &acc);
    if (acc.isStateSleep()) {
        sead::Matrix34f mtx;
        if (bomb_slot.mAttachedActorLink.hasProc()) {
            {
                auto lock = sead::makeScopedLock(mUnknown3.mLock);
                mUnknown3.mLink = bomb_slot.mBombLink;
            }

            mUnknown3.sendMessageToProcLink(&bomb_slot.mAttachedActorLink, true);

            ksys::act::ActorLinkConstDataAccess attachedAccess;
            ksys::act::acquireActor(&bomb_slot.mAttachedActorLink, &attachedAccess);
            mtx = attachedAccess.getActorMtx();
            if (attachedAccess.getProfile() == "Sandworm") {
                attachedAccess.getActorNamedBodyTransformOrMtx(&mtx, "Spine_1");
            }
        } else if (!acc.getConnectedCalcParentMtx(&mtx)) {
            mtx = acc.getActorMtx();
        }

        acc.setProperties(mtx, nullptr, nullptr, nullptr, false, 7, -1);
    }

    mMessageTransceiver.sendMessage(*getMessageTransceiverId(bomb_slot.mBombLink),
                                    ksys::MessageType(0x0800000A), nullptr, true);
    return true;
}

void ItemMgr::RemoteBombSlots::removeRemoteBomb(s32 slot) {
    auto& bomb_slot = mSlots[slot];
    if (!isBombAlive(bomb_slot.mBombLink))
        return;

    ksys::act::ActorLinkConstDataAccess acc;
    if (ksys::act::acquireActor(&bomb_slot.mBombLink, &acc) && !acc.isStateCalc()) {
        acc.deleteLater(ksys::act::BaseProc::DeleteReason::Default);
        bomb_slot.mBombLink.reset();
        bomb_slot.mFlags = 0;
        bomb_slot.mAttachedActorLink.reset();
    } else {
        mMessageTransceiver.sendMessage(*getMessageTransceiverId(bomb_slot.mBombLink),
                                        ksys::MessageType(0x08000004), nullptr, true);
    }
}

ksys::act::Actor* ItemMgr::RemoteBombSlots::spawnRemoteBomb(s32 slot,
                                                                 const sead::Matrix34f& mtx,
                                                                 s32 bomb_type,
                                                                 bool sleep_after_init) {
    auto& bomb_slot = mSlots[slot];
    if (isBombAlive(bomb_slot.mBombLink))
        return nullptr;

    bool has_lv2 = ksys::gdt::getFlag_IsGet_Obj_RemoteBombLv2();
    ksys::act::Actor* actor;
    if (bomb_type == 2 && uking::act::DamageInfoMgr::enableBoomerangRemoteBombs()) {
        if (has_lv2) {
            actor = ksys::act::ActorCreator::instance()->createActor(
                "RemoteBombBoomerang2", uking::ActorHeapUtil::instance()->getBaseProcHeap(),
                nullptr, sleep_after_init, false);
        } else {
            actor = ksys::act::ActorCreator::instance()->createActor(
                "RemoteBombBoomerang", uking::ActorHeapUtil::instance()->getBaseProcHeap(),
                nullptr, sleep_after_init, false);
        }
    } else if (has_lv2) {
        if (bomb_type == 1) {
            actor = ksys::act::ActorCreator::instance()->createActor(
                "RemoteBombCube2", uking::ActorHeapUtil::instance()->getBaseProcHeap(), nullptr,
                sleep_after_init, false);
        } else {
            actor = ksys::act::ActorCreator::instance()->createActor(
                "RemoteBomb2", uking::ActorHeapUtil::instance()->getBaseProcHeap(), nullptr,
                sleep_after_init, false);
        }
    } else {
        if (bomb_type == 1) {
            actor = ksys::act::ActorCreator::instance()->createActor(
                "RemoteBombCube", uking::ActorHeapUtil::instance()->getBaseProcHeap(), nullptr,
                sleep_after_init, false);
        } else {
            actor = ksys::act::ActorCreator::instance()->createActor(
                "RemoteBomb", uking::ActorHeapUtil::instance()->getBaseProcHeap(), nullptr,
                sleep_after_init, false);
        }
    }
    if (actor) {
        actor->setMatrix(mtx, nullptr);
        if (auto* root_ai = actor->getRootAi())
            root_ai->setI(5);
        bomb_slot.mBombLink.acquire(actor, false);
        bomb_slot.mFlags = 0;
        bomb_slot.mAttachedActorLink.reset();
    }
    return actor;
}

f32 ItemMgr::RemoteBombSlots::getRemoteBombDistance(s32 slot, const sead::Vector3f& pos) {
    auto& bomb_slot = mSlots[slot];
    f32 dist = sead::Mathf::maxNumber();
    if (isBombAlive(bomb_slot.mBombLink)) {
        ksys::act::ActorLinkConstDataAccess acc;
        ksys::act::acquireActor(&bomb_slot.mBombLink, &acc);

        const auto& actor_mtx = acc.getActorMtx();
        dist = (actor_mtx.getTranslation() - pos).length();
    }
    return dist;
}

f32 ItemMgr::RemoteBombSlots::getRemoteBombDirectionAngle(s32 slot,
                                                               const sead::Vector3f& pos) {
    auto& bomb_slot = mSlots[slot];
    f32 angle = 0.0f;
    if (isBombAlive(bomb_slot.mBombLink)) {
        ksys::act::ActorLinkConstDataAccess acc;
        ksys::act::acquireActor(&bomb_slot.mBombLink, &acc);
        const auto diff = acc.getActorMtx().getTranslation() - pos;
        angle = sead::Mathf::rad2deg(sead::Mathf::atan2(diff.x, diff.z));
    }
    return angle;
}

void ItemMgr::RemoteBombSlots::setRemoteBombStateBit(ksys::act::BaseProc* proc, s32 bit,
                                                          bool value) {
    for (auto& slot : mSlots) {
        if (slot.mBombLink.hasProcById(proc))
            slot.mFlags.changeBit(bit, value);
    }
}

void ItemMgr::RemoteBombSlots::attachRemoteBombToActor(ksys::act::BaseProc* bomb,
                                                            const ksys::act::BaseProcLink& link) {
    for (auto& slot : mSlots) {
        if (slot.mBombLink.hasProcById(bomb)) {
            slot.mAttachedActorLink = link;
            slot.mFlags.setBit(4);
        }
    }
}

void ItemMgr::RemoteBombSlots::detachRemoteBomb(ksys::act::BaseProc* bomb) {
    for (auto& slot : mSlots) {
        if (slot.mBombLink.hasProcById(bomb)) {
            slot.mAttachedActorLink.reset();
            slot.mFlags.resetBit(4);
        }
    }
}

void ItemMgr::RemoteBombSlots::handleAck(const ksys::MessageAck& ack) {
    if (ack.getType().value != 0x0800003C)
        return;

    for (auto& slot : mSlots) {
        const auto& dest = ack.getDestination();
        const auto* id = getMessageTransceiverId(slot.mBombLink);
        if (dest.queue_id == id->queue_id && dest.id == id->id) {
            slot.mFlags.changeBit(1, ack.isDestinationValid() && ack.isSuccess());
            break;
        }
    }
}

bool ItemMgr::RemoteBombSlots::isRemoteBombAlive(s32 slot) {
    return isBombAlive(mSlots[slot].mBombLink);
}

}  // namespace uking