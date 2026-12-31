#pragma once
#include <stdint.h>

namespace vp {
namespace pe {

enum class PcCall : uint8_t {
    None, Hud, Bank, Stash, Cash, Total, Ready, CurrencyDef, ForEach, ItemLookup, EntityFromHandle, InventoryCash, Pay,
    NewTransaction, FindSlots, MakeChange, AddChange, FreeChange, Commit, Free, FindRemovals, Remove, Count,
    ScriptProgram = Count, Pin, Unpin,
    ScriptEnter, ScriptLeave, ScriptFind, PlayerRef,
    EntityObject, VehicleObject, PartsOf, PartIn, PiecesOf, TakeOff, TakeOffItem, PieceKeyOf, PieceReady, PieceLoad,
    OutfitNew, OutfitTie, OutfitFill, OutfitBuild, OutfitBuilt, OutfitFree, FitPart, PartSlots, SlotParts, ModelInfo, LookKey, LookFile, PutOn, OnlyPerson,
    HidePiece,
    WeaponOf,
    MenuLayout, MenuEvent, MenuButtons,
    BoneIndex, EvalPose, ParentOf, SkeletonOf, HandleOf,
    PedsNear,
    Native,
    Ahead0, Ahead1, Ahead2, Ahead3, Ahead4, Ahead5
};
uint64_t pc_money_call(PcCall which);
uint64_t pc_money_player();
constexpr uint32_t kPcNoTransaction = 0xffffffffu;

}
}
