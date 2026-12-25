#pragma once

#include <heap/seadDisposer.h>

namespace uking {

// TODO: stub
class AmiiboMgr {
    SEAD_SINGLETON_DISPOSER(AmiiboMgr)
    AmiiboMgr();
    ~AmiiboMgr();

public:
    bool isAmiiboAllowed();
};

}  // namespace uking
