#pragma once

#include <heap/seadDisposer.h>
#include "KingSystem/ActorSystem/actBaseProc.h"
#include "math/seadBoundBox.h"
#include "math/seadSphere.h"

namespace ksys::gfx {

struct IdAnalyzeResult {
    enum class Mode : u32 {
        Area = 0,
        Point = 1,
    };

    bool mIsValid{false};
    ksys::act::BaseProc** mTargetActorPtr{nullptr};
    sead::BoundBox2f mScreenBoundBox;
    sead::Sphere3f mWorldSphere;
    f32 mDepth{0.0f};
    sead::Vector2f mAnalyzePos{0.0f, 0.0f};
    sead::Vector2f mAnalyzeSize{0.36f, 0.48f};
    Mode mMode{Mode::Area};
    u32 mViewIdxMaybe{0};
    f32 mVisibleRatio{0.0f};

    IdAnalyzeResult();
};
KSYS_CHECK_SIZE_NX150(IdAnalyzeResult, 0x50);

// TODO: stub
struct DepthAnalyzer {
    u8 _0[0x18];
    u8* _18;
};

// TODO: stub
class System {
    SEAD_SINGLETON_DISPOSER(System)
    System();
    ~System();

public:
    IdAnalyzeResult* getIdAnalyzerOwner() const;
    void acquireIdAnalyzerOwner(IdAnalyzeResult* result);
    void releaseIdAnalyzerOwner(IdAnalyzeResult* result);
    void setScopeCameraMode(s32 mode);
    void setScopeFlag(bool flag);

    u8 _20[0x378 - 0x20];
    DepthAnalyzer* mDepthAnalyzer;
};

}  // namespace ksys::gfx