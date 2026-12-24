#pragma once

namespace emberpulse {
class LvglLock {
  public:
    LvglLock();
    ~LvglLock();
    LvglLock(const LvglLock &) = delete;
    LvglLock &operator=(const LvglLock &) = delete;
};

class DisplayDriver {
  public:
    void init();
};
}
