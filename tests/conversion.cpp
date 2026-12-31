#include "../payload/convert/progress.h"
#include <cassert>
#include <cstring>

int main() {
    using namespace std::chrono;
    convert::Progress watch;
    const convert::Progress::Time start{};
    char text[320];
    assert(!watch.waiting(start));
    watch.update(true, 0, 0, 0, "archive", start);
    assert(!watch.report(text, sizeof text, start + seconds(9)));
    assert(watch.report(text, sizeof text, start + seconds(10)));
    assert(std::strstr(text, "Reading archive"));
    assert(!watch.report(text, sizeof text, start + seconds(11)));
    for (unsigned i = 1; i <= 534; ++i) {
        const auto now = start + seconds(11 + i);
        watch.update(false, i, 534, 0, "Vehicles", now);
        assert(watch.waiting(now));
        if (watch.report(text, sizeof text, now)) assert(!std::strstr(text, "stalled"));
    }
    const auto last = start + seconds(545);
    assert(watch.waiting(last + seconds(179)));
    assert(!watch.waiting(last + seconds(180)));
    assert(watch.report(text, sizeof text, last + seconds(180)));
    assert(std::strstr(text, "stalled") && std::strstr(text, "534/534"));
    watch.end();
    assert(!watch.report(text, sizeof text, last + seconds(220)));
}
