#include "../../host/core/money.h"
#include "thread.h"
#include "vicehook.h"
#include "vise_core.h"

namespace vp {
namespace pe {
namespace {

constexpr uint32_t kWallet = 0x96F2DE61u, kBank = 0x545AA73Au, kStash = 0xA1768710u;
constexpr int64_t kMost = 999999999, kNo = -1;

vise_status_t says(vise_native_ctx_v1* c, int64_t v) { return c->returns[0] = static_cast<uint64_t>(v), c->return_count = 1, VISE_OK; }
int64_t least(int64_t a, int64_t b) { return a < b ? a : b; }
int64_t has(Account a) {
    int64_t v = 0;
    return tick_thread() && money_balance(a, &v) == MoneyResult::Ok ? v : kNo;
}
int64_t in_table(int which) {
    static const auto get = vicehook_fn<int64_t, int>("moneyGet");
    return tick_thread() && get ? get(which) : kNo;
}
int64_t put(Account a, int64_t amount) {
    int64_t fits = 0, given = 0;
    if (!tick_thread() || money_room(a, amount, &fits) != MoneyResult::Ok) return kNo;
    if (fits <= 0) return 0;
    const MoneyResult r = money_give(a, least(fits, amount), &given);
    return r == MoneyResult::Ok ? given : r == MoneyResult::Full ? 0 : kNo;
}

constexpr uint32_t kHoldMs = 2000;
struct Taken { bool waiting; int64_t until; uint32_t at; };
Taken g_taken[2];
bool still_leaving(Account a, int64_t now) {
    Taken& t = g_taken[a == Account::BuckMe];
    if (t.waiting && (now <= t.until || clock_ms() - t.at >= kHoldMs)) t.waiting = false;
    return t.waiting;
}
int64_t take(Account a, int64_t amount, int64_t now) {
    if (still_leaving(a, now)) return kNo;
    const MoneyResult r = money_take(a, amount);
    if (r == MoneyResult::Ok) g_taken[a == Account::BuckMe] = {true, now - amount, clock_ms()};
    return r == MoneyResult::Ok ? amount : r == MoneyResult::NotEnough ? 0 : kNo;
}

vise_status_t add_cash(vise_native_ctx_v1* c) {
    if (c->arg_count < 2) return VISE_ERR_INVALID_ARG;
    const uint32_t bucket = static_cast<uint32_t>(c->args[0]);
    const int64_t delta = static_cast<int64_t>(c->args[1]);
    if (delta < -kMost || delta > kMost) return says(c, kNo);
    if (bucket == kStash) return says(c, delta ? kNo : in_table(1));
    if (bucket != kWallet && bucket != kBank) return says(c, kNo);
    const Account a = bucket == kBank ? Account::BuckMe : Account::Cash;
    const int64_t now = has(a);
    if (now < 0 || !delta) return says(c, now);
    if (delta > 0) {
        const int64_t in = put(a, delta);
        return says(c, in < 0 ? kNo : now + in);
    }
    const int64_t want = least(-delta, now);
    if (!want) return says(c, now);
    return says(c, take(a, want, now) == want ? now - want : kNo);
}
vise_status_t bank_balance(vise_native_ctx_v1* c) {
    const int64_t mine = has(Account::BuckMe), saved = mine < 0 ? kNo : in_table(3);
    return says(c, mine < 0 ? kNo : mine + (saved > 0 ? saved : 0));
}
vise_status_t bank_credit(vise_native_ctx_v1* c) {
    if (c->arg_count < 1) return VISE_ERR_INVALID_ARG;
    const int64_t amount = static_cast<int64_t>(c->args[0]);
    return says(c, amount < 1 || amount > kMost ? kNo : put(Account::BuckMe, amount));
}
vise_status_t bank_room(vise_native_ctx_v1* c) {
    int64_t fits = 0;
    return says(c, tick_thread() && money_room(Account::BuckMe, kMost, &fits) == MoneyResult::Ok ? fits : kNo);
}
vise_status_t bank_debit(vise_native_ctx_v1* c) {
    if (c->arg_count < 1) return VISE_ERR_INVALID_ARG;
    const int64_t amount = static_cast<int64_t>(c->args[0]), now = has(Account::BuckMe);
    return says(c, amount < 1 || amount > kMost || now < 0 ? kNo : take(Account::BuckMe, amount, now));
}

}

const ViseOwn kMoneyOwn[] = {
    {0x5649534543415331ull, "_ADD_CASH", add_cash},       {0x5649534542414E4Bull, "_GET_BANK_BALANCE", bank_balance},
    {0x4C5842414E4B3031ull, "_LX_BANK", bank_balance},    {0x56495345424B4352ull, "_BANK_CREDIT", bank_credit},
    {0x56495345424B524Dull, "_BANK_ROOM", bank_room},     {0x56495345424B4442ull, "_BANK_DEBIT", bank_debit},
};
const int kMoneyOwnCount = sizeof kMoneyOwn / sizeof kMoneyOwn[0];

}
}
