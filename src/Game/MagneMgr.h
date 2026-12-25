#pragma once

#include <heap/seadDisposer.h>

namespace uking {

// TODO: stub
class MagneMgr {
    SEAD_SINGLETON_DISPOSER(MagneMgr)
    MagneMgr();
    ~MagneMgr();

public:
    bool isMagneGrabbing() const;
};

}  // namespace uking
