#pragma once

#include <container/seadBuffer.h>
#include <heap/seadDisposer.h>
#include <prim/seadRuntimeTypeInfo.h>

namespace uking::ui {

// TODO: stub
class Screen {
public:
    virtual ~Screen();
    SEAD_RTTI_BASE(Screen)

    virtual bool isEnableControl();
    virtual void open(s32);
    virtual void close(s32);
};

// TODO: stub
class ScreenAppCamera : public Screen {
    SEAD_RTTI_OVERRIDE(ScreenAppCamera, Screen)
};

// TODO: stub
class ScreenMgr {
    SEAD_SINGLETON_DISPOSER(ScreenMgr)
    ScreenMgr();
    ~ScreenMgr();

public:
    Screen* getScreen(s32 idx) { return mScreens[idx]; }

    u8 _20[0x28 - 0x20];
    sead::Buffer<Screen*> mScreens;
};

}  // namespace uking::ui
