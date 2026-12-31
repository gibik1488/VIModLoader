#include "pc_people.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#include "../../host/core/game_clock.h"
#include "../../host/core/look.h"
#include "../../host/core/native_bridge.h"
#include "../../host/core/script_types.h"
#include "../../host/core/spawn.h"
#include "../../host/core/tick.h"
#include "../win32/pcimage.h"
#include "abi.h"
#include "pc_call.h"
#include "pc_world.h"

namespace vp {
namespace pe {
void logf(const char* format, ...) __attribute__((format(printf, 1, 2)));
namespace {

constexpr uint64_t kHasModel = 0x622A2E49ED7C4747ull, kRequestModel = 0x9DB903CF05D701C5ull, kModelDone = 0xD742B065B5269106ull;
constexpr uint64_t kIsPedModel = 0x292E82253C0F6216ull, kPlayerPed = 0x6471F11FF69D8A77ull, kResetAlpha = 0xB88626548BB4610Bull;
constexpr uint64_t kProofs = 0x9076F4470511F663ull, kClearTasks = 0x834CDF67555CB075ull;

PcPeopleStats g_stats;

template <class T> uint64_t bits(T v) { uint64_t c = 0; memcpy(&c, &v, sizeof v); return c; }
uint64_t two(float a, float b) { return bits(a) | bits(b) << 32; }
void remove(EntityRef who) {
    pc_call(kMissionEntity, who.a, who.b, 1, 1);
    pc_call(kDeleteEntity, reinterpret_cast<uint64_t>(&who));
}
constexpr uint32_t kKeepFree = 16;
bool may_ask() { return in_script() && !in_call() && !clock_needs_own() && spawn_slots_free() > kKeepFree; }

enum class Step : uint8_t { Empty, Waiting, Making, Ready, Given, Failed, Leaving, Model };
struct Ask {
    Step step;
    uint8_t tries;
    uint32_t number, turn;
    uint64_t name;
    ScriptHold job;
    EntityRef who;
};
constexpr int kAsks = 96, kAtOnce = 8, kTries = 3;
constexpr float kUnder = 30.f;
constexpr uint32_t kIndexBits = 14, kTurns = 0x3FFFF;
Ask g_asks[kAsks];
uint32_t g_turn;

Ask* ask_of(const uint32_t* token) {
    const uint32_t i = token ? *token & ((1u << kIndexBits) - 1) : 0;
    return i && i <= kAsks && g_asks[i - 1].step != Step::Empty && g_asks[i - 1].turn == *token >> kIndexBits ? &g_asks[i - 1] : nullptr;
}
int count(Step what) {
    int n = 0;
    for (const Ask& a : g_asks) n += a.step == what;
    return n;
}
void begin(Ask* a) {
    if (count(Step::Making) + count(Step::Leaving) >= kAtOnce || !may_ask()) return;
    const PcAnswer me = pc_call(kPlayerPed), at = pc_call(kGetEntityCoords, me.a, me.b, 1);
    float pos[3];
    memcpy(pos, &at, sizeof pos);
    pos[2] -= kUnder;
    if (spawn_ped_begin(a->name, pos, 0.f, &a->job)) a->step = Step::Making;
    else if (++a->tries == kTries) a->step = Step::Failed;
}
void look(Ask* a) {
    if (a->step == Step::Waiting) return begin(a);
    if (a->step != Step::Making && a->step != Step::Leaving) return;
    const SpawnState now = spawn_poll(&a->job, &a->who);
    if (now == SpawnState::Busy) return;
    if (a->step == Step::Leaving) {
        if (now == SpawnState::Done) remove(a->who);
        *a = Ask{};
    } else if (now == SpawnState::Done) {
        pc_call(kFreezeEntity, a->who.a, a->who.b, 1);
        a->step = Step::Ready;
    } else {
        a->step = ++a->tries == kTries ? Step::Failed : Step::Waiting;
        if (a->step == Step::Failed) g_stats.failed++, logf("[pe] el juego no hace a la persona del modelo %#llx", static_cast<unsigned long long>(a->name));
    }
}

uint32_t* request(uint32_t* token, uint32_t number) {
    if (!token) return token;
    *token = 0;
    const uint64_t name = look_name_of(number);
    if (!name) return token;
    for (int i = 0; i < kAsks; i++) {
        Ask& a = g_asks[i];
        if (a.step != Step::Empty) continue;
        const bool person = static_cast<uint32_t>(pc_call(kIsPedModel, name).a) != 0;
        g_turn = g_turn % kTurns + 1;
        a = Ask{person ? Step::Waiting : Step::Model, 0, number & kNoModel, g_turn, name, {}, {}};
        if (person) begin(&a);
        else pc_call(kRequestModel, name, 0);
        *token = g_turn << kIndexBits | static_cast<uint32_t>(i + 1);
        return token;
    }
    logf("[pe] demasiados modelos pedidos a la vez: %d", kAsks);
    return token;
}
void request_plain(uint32_t* token, const uint32_t* number, const void*, const uint32_t*, uint8_t, uint8_t, uint8_t, const void*) {
    if (number) request(token, *number);
}
bool model_there(uint64_t name) { return name && static_cast<uint32_t>(pc_call(kHasModel, name).a) != 0; }
uint8_t loaded(const uint32_t* token) {
    Ask* const a = ask_of(token);
    if (!a) return 0;
    if (a->step == Step::Model) return model_there(a->name) || (pc_call(kRequestModel, a->name, 0), false);
    look(a);
    return a->step == Step::Ready || a->step == Step::Given;
}
uint8_t number_loaded(uint32_t number) { return model_there(look_name_of(number)); }
void release(uint32_t* token) {
    Ask* const a = ask_of(token);
    if (token) *token = 0;
    if (!a) return;
    if (a->step == Step::Making) return void(a->step = Step::Leaving);
    if (a->step == Step::Ready) remove(a->who);
    if (a->step == Step::Model) pc_call(kModelDone, a->name);
    *a = Ask{};
}

constexpr uint32_t kParamsMark = 0x7650504Du;
struct Params { uint8_t mods[0x10]; uint32_t mark, number, pad[2]; float place[16]; };
static_assert(offsetof(Params, mark) == 0x10 && offsetof(Params, place) == 0x20 && sizeof(Params) == 0x60, "sin pisar los huecos que escribe el mod");
uint8_t* params_for(uint8_t* out, const uint32_t* number, const float* place) {
    if (!out || !number || !place) return out;
    Params p{};
    p.mark = kParamsMark, p.number = *number & kNoModel;
    memcpy(p.place, place, sizeof p.place);
    memcpy(out, &p, sizeof p);
    return out;
}
uint64_t create(const uint8_t* params) {
    if (!params) return 0;
    Params p;
    memcpy(&p, params, sizeof p);
    if (p.mark != kParamsMark) return 0;
    for (Ask& a : g_asks) {
        if (a.step != Step::Ready || a.number != p.number) continue;
        a.step = Step::Given;
        const EntityRef who = a.who;
        const float* const at = p.place + 12;
        pc_call(kPlaceEntity, who.a, who.b, two(at[0], at[1]), bits(at[2]), 0, 0, 0, bits(0.f));
        pc_call(kSetEntityHeading, who.a, who.b, bits(atan2f(p.place[1], p.place[0]) * 57.29577951f));
        pc_call(kFreezeEntity, who.a, who.b, 0);
        const uint64_t object = pc_world_keep({who.a, who.b});
        if (!object) { remove(who); return 0; }
        g_stats.given++;
        return object;
    }
    return 0;
}
void add_to_world(uint64_t object, uint32_t, uint32_t, uint32_t, uint64_t, uint8_t) {
    WorldRef who;
    if (pc_world_who(object, &who)) pc_call(kSetEntityVisible, who.a, who.b, 1);
}
void as_it_comes(uint64_t, uint32_t, uint32_t) {}
void reset_alpha(uint64_t object) {
    WorldRef who;
    if (pc_world_who(object, &who)) pc_call(kResetAlpha, who.a, who.b);
}
void clear_tasks(uint64_t object) {
    WorldRef who;
    if (pc_world_who(object, &who)) pc_call(kClearTasks, who.a, who.b, 0, 1);
}

struct Proof { uint64_t object; uint32_t mask; };
constexpr uint32_t kMask[] = {1, 2, 8, 16, 0, 0, 4, 0, 32, 64, 0, 128};
Proof g_proof;
uint64_t proof_of(uint64_t object) {
    WorldRef who;
    return pc_world_who(object, &who) ? object : 0;
}
void proof_set(uint64_t object, uint32_t what, uint8_t on) {
    WorldRef who;
    if (what >= sizeof kMask / sizeof kMask[0] || !kMask[what] || !pc_world_who(object, &who)) return;
    if (g_proof.object != object) g_proof = {object, 0};
    g_proof.mask = on ? g_proof.mask | kMask[what] : g_proof.mask & ~kMask[what];
    pc_call(kProofs, who.a, who.b, g_proof.mask, g_proof.mask != 0);
}

constexpr uint32_t kMostLooks = 64;
PieceKey* pick_look(PieceKey* out, uint32_t number, const uint8_t*) {
    static uint32_t dice = 0x9E3779B9u;
    if (!out) return out;
    *out = {};
    PieceKey key;
    uint32_t n = 0;
    for (; n < kMostLooks; n++) {
        look_whole(&key, number & kNoModel, n);
        if (!key.item) break;
    }
    if (!n) return out;
    dice ^= dice << 13, dice ^= dice >> 17, dice ^= dice << 5;
    look_whole(out, number & kNoModel, dice % n);
    return out;
}
bool wear(const WorldRef& who, const PieceKey& key, uint8_t how) {
    constexpr uint64_t kMarkAt = 0x3D8;
    const uint64_t file = look_file(key);
    uint64_t mark = 0;
    if (!file) return false;
    memcpy(&mark, reinterpret_cast<const void*>(file + kMarkAt), sizeof mark);
    return look_put_on(who, key, how, mark);
}
struct Dress { uint64_t object; uint32_t entity; PieceKey key; uint8_t how; int frames; };
constexpr int kDresses = 96, kDressFrames = 900;
Dress g_dresses[kDresses];
bool dress_now(const Dress& d) {
    WorldRef who;
    if (!pc_world_who(d.object, &who) || world_entity(who) != d.entity) return true;
    return wear(who, d.key, d.how);
}
void put_on(uint32_t* token, uint64_t object, uint8_t how, const PieceKey* key, uint8_t, const uint64_t*) {
    if (token) *token = 0;
    WorldRef who;
    if (!key || !key->item || !pc_world_who(object, &who)) return;
    const Dress d = {object, world_entity(who), *key, how, kDressFrames};
    if (dress_now(d)) return;
    look_load(d.key);
    Dress* place = nullptr;
    for (Dress& o : g_dresses)
        if (o.object == object || (!o.frames && !place)) place = &o;
    if (place) *place = d;
}
uint8_t put_piece(uint64_t object, const PieceKey* key, uint8_t, uint32_t, uint64_t, uint64_t, const void*, const void*) {
    WorldRef who;
    return key && pc_world_who(object, &who) && wear(who, *key, 1);
}
void take_piece(uint64_t object, uint32_t item, uint64_t) {
    WorldRef who;
    if (pc_world_who(object, &who)) look_take_off_item(world_entity(who), item, 0);
}
constexpr uint32_t kOtherSex = 0xF6A70676u;
uint8_t first_sex(uint32_t type) { return type == 0 || type == kOtherSex; }
uint64_t wearing(uint32_t entity) { return look_pieces(entity); }
uint64_t coming(uint64_t, uint32_t) { return 0; }

void destroy(uint64_t object, uint8_t);

struct alignas(16) Car { uint64_t methods; uint8_t a[0x18]; uint64_t model; uint8_t b[8]; uint8_t kind; uint8_t c[0x6B]; uint32_t entity; uint8_t d[0x60]; };
static_assert(offsetof(Car, model) == 0x20 && offsetof(Car, kind) == 0x30 && offsetof(Car, entity) == 0x9C && sizeof(Car) == 0x100, "vehiculo de PC");
struct Pool { const Car* items; uint32_t size, capacity; uint64_t other[3]; const uint32_t* lives; uint32_t mask; };
static_assert(offsetof(Pool, lives) == 0x28 && offsetof(Pool, mask) == 0x30, "almacen de PC");
constexpr int kCars = 32;
constexpr uint32_t kCarLives = 1u << 17;
constexpr uint8_t kVehicle = 2;
const uint64_t g_no_methods[32] = {};
Car g_cars[kCars];
WorldRef g_car_refs[kCars];
uint32_t g_car_lives[kCars], g_car_turn;
struct CarAsk { bool busy; uint64_t name; ScriptHold job; } g_car_asks[kCars];
const Pool g_pool = {g_cars, sizeof(Car), kCars, {}, g_car_lives, kCarLives};
const Pool* const g_pool_at = &g_pool;

int car_of(uint64_t object) {
    const uint64_t i = (object - reinterpret_cast<uint64_t>(g_cars)) / sizeof(Car);
    return object >= reinterpret_cast<uint64_t>(g_cars) && i < kCars && object == reinterpret_cast<uint64_t>(&g_cars[i]) && g_car_lives[i] ? static_cast<int>(i) : -1;
}
struct CarForm { uint64_t name; uint8_t a[0x18]; float place[3], none, heading; };
static_assert(offsetof(CarForm, place) == 0x20 && offsetof(CarForm, heading) == 0x30, "encargo de PC");
int32_t create_car(const CarForm* form, const uint8_t*, int32_t* answer) {
    constexpr int32_t kTaken = 5, kRefused = 0;
    if (answer) *answer = kRefused;
    if (!form || !form->name || !may_ask()) return -1;
    for (int i = 0; i < kCars; i++) {
        CarAsk& a = g_car_asks[i];
        if (a.busy || g_car_lives[i]) continue;
        if (!spawn_vehicle_begin(form->name, form->place, form->heading, &a.job)) return -1;
        a.busy = true, a.name = form->name;
        if (answer) *answer = kTaken;
        return i + 1;
    }
    return -1;
}
void look_cars() {
    for (int i = 0; i < kCars; i++) {
        CarAsk& a = g_car_asks[i];
        if (g_car_lives[i] && world_entity(g_car_refs[i]) != g_cars[i].entity) g_car_lives[i] = 0;
        if (!a.busy) continue;
        EntityRef who;
        const SpawnState now = spawn_poll(&a.job, &who);
        if (now == SpawnState::Busy) continue;
        a.busy = false;
        if (now == SpawnState::Failed) { g_stats.failed++; continue; }
        g_car_refs[i] = {who.a, who.b};
        memset(static_cast<void*>(&g_cars[i]), 0, sizeof g_cars[i]);
        g_cars[i].methods = reinterpret_cast<uint64_t>(g_no_methods), g_cars[i].model = look_model(a.name, nullptr);
        g_cars[i].kind = kVehicle, g_cars[i].entity = world_entity(g_car_refs[i]);
        g_car_turn = (g_car_turn + 1) & (kCarLives - 1);
        g_car_lives[i] = kCarLives | g_car_turn;
        g_stats.cars++;
    }
}

void handle_of(uint64_t object, uint64_t* out, uint32_t) {
    WorldRef who{};
    const int car = car_of(object);
    if (car >= 0) who = g_car_refs[car];
    else pc_world_who(object, &who);
    if (out) out[0] = who.a, out[1] = who.b;
}
void destroy(uint64_t object, uint8_t) {
    uint64_t who[2];
    handle_of(object, who, 0);
    if (who[0]) remove({who[0], who[1]});
}

struct Loose { bool busy; ScriptHold job; } g_loose[32];

}

const PcFar* pc_people_far() {
#define VP_FAR(rva, f) {rva, reinterpret_cast<uint64_t>(&Ms<&f>::call)}
    static const PcFar list[] = {
        VP_FAR(0x3B25440, request), VP_FAR(0x7A0F90, request_plain), VP_FAR(0x3B254C0, loaded), VP_FAR(0x52D56F0, release), VP_FAR(0x5F30E0, number_loaded),
        VP_FAR(0x9AC2E0, params_for), VP_FAR(0x3B6A750, create), VP_FAR(0x128AC60, as_it_comes), VP_FAR(0xCB5900, add_to_world),
        VP_FAR(0x75F0E0, pick_look), VP_FAR(0x2797AE0, put_on), VP_FAR(0x3C28C50, reset_alpha), VP_FAR(0x157B710, proof_of), VP_FAR(0x3DD960, proof_set),
        VP_FAR(0x44F7690, clear_tasks), VP_FAR(0x9EA7E0, destroy), VP_FAR(0x2A6520, handle_of), VP_FAR(0x4ABE250, create_car),
        VP_FAR(0x2778520, put_piece), VP_FAR(0x2F7FB70, take_piece), VP_FAR(0x4EAD9E0, first_sex), VP_FAR(0x50A16E0, wearing), VP_FAR(0x8746B0, coming),
        {0, 0}};
    return list;
}
void pc_people_install() {
    constexpr uint32_t kPcVehiclePool = 0xABBE8C8;
    pc_shown(kPcVehiclePool, 8, reinterpret_cast<uint64_t>(&g_pool_at));
}
void pc_people_frame() {
    if (!in_script() || in_call()) return;
    for (Ask& a : g_asks) look(&a);
    look_cars();
    for (Dress& d : g_dresses)
        if (d.frames && (--d.frames == 0 || dress_now(d))) d = Dress{};
    for (Loose& l : g_loose) {
        EntityRef who;
        if (l.busy && spawn_poll(&l.job, &who) != SpawnState::Busy) l.busy = false;
    }
}

namespace {
struct Maker { uint64_t native, task; uint32_t cell; };
constexpr Maker kMakers[] = {{kCreateObject, kObjectTask, 10}, {kCreatePed, kPedTask, 13}, {kCreateVehicle, kVehicleTask, 13}};
constexpr uint32_t kAnyType = 0x8000002Eu;
bool g_any;
}
bool pc_people_type(uint64_t native, uint64_t* cells, uint32_t count) {
    g_any = false;
    for (const Maker& m : kMakers) {
        if (m.native != native || m.cell >= count || static_cast<uint32_t>(cells[m.cell]) != kAnyType) continue;
        const uint32_t type = may_ask() ? spawn_type_now(m.task) : 0;
        if (!type) return false;
        cells[m.cell] = type;
        g_any = true;
    }
    return true;
}
void pc_people_made(uint64_t native, uint64_t task) {
    if (!g_any) return;
    g_any = false;
    for (const Maker& m : kMakers)
        for (Loose& l : g_loose)
            if (m.native == native && !l.busy) return void(l.busy = spawn_adopt(task, &l.job));
}
PcPeopleStats pc_people_stats() {
    PcPeopleStats s = g_stats;
    s.making = static_cast<uint32_t>(count(Step::Making) + count(Step::Waiting)), s.ready = static_cast<uint32_t>(count(Step::Ready));
    return s;
}

}
}
