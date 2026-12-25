#pragma once

#include <heap/seadDisposer.h>

namespace uking {

// TODO: stub
class IceMakerMgr {
    SEAD_SINGLETON_DISPOSER(IceMakerMgr)
    IceMakerMgr();
    ~IceMakerMgr();

public:
    void recreatePreviewBlock();
};

}  // namespace uking
