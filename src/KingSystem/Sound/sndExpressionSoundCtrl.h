#pragma once

#include <heap/seadDisposer.h>

namespace ksys::snd {

// TODO: stub
class ExpressionSoundCtrl {
    SEAD_SINGLETON_DISPOSER(ExpressionSoundCtrl)
    ExpressionSoundCtrl();
    ~ExpressionSoundCtrl();

public:
    void startIceMakerFilter();
    void stopIceMakerFilter();
    void startStopTimerFilter();
    void stopStopTimerFilter();
    void startMagnetgloveFilter();
    void stopMagnetgloveFilter();
};

}  // namespace ksys::snd
