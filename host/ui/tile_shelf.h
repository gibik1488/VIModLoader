#pragma once
#include <stdint.h>

namespace vp {
namespace ui {

template <class T, int kMost> class TileShelf {
public:
    T* put(T* t, uint64_t key) {
        Kept* to = kept_;
        for (Kept& k : kept_) {
            if (!k.t) { to = &k; break; }
            if (k.when < to->when) to = &k;
        }
        T* const out = to->t;
        return *to = {t, key, ++now_}, out;
    }
    T* take(uint64_t key) {
        for (Kept& k : kept_)
            if (k.t && k.key == key) {
                T* const t = k.t;
                return k.t = nullptr, t;
            }
        return nullptr;
    }
    template <class F> bool empty(F give) {
        bool any = false;
        for (Kept& k : kept_)
            if (k.t) give(k.t), k.t = nullptr, any = true;
        return any;
    }

private:
    struct Kept { T* t; uint64_t key, when; };
    Kept kept_[kMost] = {};
    uint64_t now_ = 0;
};

}
}
