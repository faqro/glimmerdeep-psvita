#pragma once
#include "core/types.hpp"
#include "data/items.hpp"
#include "net/net.hpp"
#include <cmath>
#include <string>

namespace Net {

// Wire names are lower-case ('super_rare'), unlike Data::rarityName
inline const char* rarityWire(ItemRarity r) {
    switch (r) {
        case ItemRarity::Common:    return "common";
        case ItemRarity::Uncommon:  return "uncommon";
        case ItemRarity::Rare:      return "rare";
        case ItemRarity::SuperRare: return "super_rare";
        case ItemRarity::Secret:    return "secret";
    }
    return "common";
}

inline ItemRarity rarityFromWire(const std::string& s) {
    std::string l;
    for (char c : s) l += static_cast<char>((c >= 'A' && c <= 'Z') ? c + 32 : c);
    if (l == "uncommon") return ItemRarity::Uncommon;
    if (l == "rare") return ItemRarity::Rare;
    if (l == "super_rare") return ItemRarity::SuperRare;
    if (l == "secret") return ItemRarity::Secret;
    return ItemRarity::Common;
}

inline Json inventoryToJson(const PlayerStateSnapshot& ps) {
    Json inv = Json::array();
    for (int s = 0; s < 3; ++s) {
        const auto& it = ps.inventory[s];
        if (!it.valid) { inv.push(Json()); continue; }
        Json ij = Json::object();
        ij.set("instanceId", it.instanceId); ij.set("id", it.id); ij.set("name", it.name);
        ij.set("category", it.category == ItemCategory::Weapon ? "weapon" : (it.category == ItemCategory::Consumable ? "consumable" : "artifact"));
        ij.set("rarity", rarityWire(it.rarity));
        ij.set("description", it.description);
        ij.set("uses", it.uses); ij.set("maxUses", it.maxUses); ij.set("iconKey", it.iconKey);
        inv.push(ij);
    }
    return inv;
}

inline Json statusEffectsToJson(const PlayerStateSnapshot& ps) {
    Json arr = Json::array();
    for (const auto& se : ps.statusEffects) {
        Json sj = Json::object();
        sj.set("id", Data::statusMeta(se.id).key);
        sj.set("remainingMs", se.remainingMs);
        sj.set("isPositive", se.isPositive);
        arr.push(sj);
    }
    return arr;
}

inline void parseInventoryJson(const Json& arr, PlayerStateSnapshot& out) {
    for (auto& it : out.inventory) it = InventoryItem{};
    int s = 0;
    for (const auto& ij : arr.items()) {
        if (s >= 3) break;
        InventoryItem& it = out.inventory[s++];
        if (!ij.isObject()) continue;
        it.instanceId = ij.get("instanceId").asString("");
        it.id = ij.get("id").asString("");
        if (it.id.empty()) continue;
        it.name = ij.get("name").asString(it.id);
        std::string cat = ij.get("category").asString("weapon");
        it.category = cat == "consumable" ? ItemCategory::Consumable : (cat == "artifact" ? ItemCategory::Artifact : ItemCategory::Weapon);
        it.rarity = rarityFromWire(ij.get("rarity").asString("common"));
        it.description = ij.get("description").asString("");
        it.uses = static_cast<int>(ij.get("uses").asInt(0));
        it.maxUses = static_cast<int>(ij.get("maxUses").asInt(0));
        it.iconKey = ij.get("iconKey").asString("");
        it.valid = true;
    }
}

inline void parseStatusEffectsJson(const Json& arr, PlayerStateSnapshot& out) {
    out.statusEffects.clear();
    for (const auto& se : arr.items()) {
        out.statusEffects.push_back({
            Data::statusFromKey(se.get("id").asString("")),
            static_cast<float>(se.get("remainingMs").asNumber(0.0)),
            se.get("isPositive").asBool(true)
        });
    }
}

// Everything a snapshot carries except live shots (those travel in pstate only)
inline Json snapshotToJson(const PlayerStateSnapshot& ps) {
    Json pj = Json::object();
    pj.set("id", ps.id); pj.set("name", ps.name); pj.set("paletteId", ps.paletteId);
    if (!ps.petId.empty()) pj.set("petId", ps.petId);
    pj.set("gx", ps.gx); pj.set("gy", ps.gy);
    pj.set("x", std::round(ps.x * 10.0) / 10.0);
    pj.set("y", std::round(ps.y * 10.0) / 10.0);
    pj.set("vx", static_cast<int>(std::lround(ps.vx))); pj.set("vy", static_cast<int>(std::lround(ps.vy)));
    pj.set("aimAngle", std::round(ps.aimAngle * 1000.0) / 1000.0);
    pj.set("hp", ps.hp); pj.set("maxHp", ps.maxHp);
    pj.set("shield", ps.shield);
    pj.set("stamina", ps.stamina); pj.set("maxStamina", ps.maxStamina);
    pj.set("shards", ps.shards);
    pj.set("downed", ps.downed); pj.set("downedTimerMs", ps.downedTimerMs);
    pj.set("dodging", ps.dodging); pj.set("activeSlot", ps.activeSlot);
    pj.set("inExitReady", ps.inExitReady);
    pj.set("animState", ps.animState); pj.set("flipX", ps.flipX);
    pj.set("inventory", inventoryToJson(ps));
    pj.set("statusEffects", statusEffectsToJson(ps));
    if (ps.chilled) pj.set("chilled", true);
    return pj;
}

// The host's saved copy of a reconnecting player (a `start` message's restorePlayer), as the local player's state
inline void restoreSnapshotFromJson(const Json& restore, PlayerStateSnapshot& p) {
    p.id = g_net.localPeerId;
    p.name = g_net.localName;
    p.paletteId = restore.get("paletteId").asString(g_net.localPaletteId);
    p.gx = static_cast<int>(restore.get("gx").asInt(0));
    p.gy = static_cast<int>(restore.get("gy").asInt(2));
    p.x = static_cast<float>(restore.get("x").asNumber(88.0));
    p.y = static_cast<float>(restore.get("y").asNumber(88.0));
    p.hp = static_cast<int>(restore.get("hp").asInt(16));
    p.maxHp = static_cast<int>(restore.get("maxHp").asInt(16));
    p.shield = static_cast<int>(restore.get("shield").asInt(0));
    p.stamina = static_cast<float>(restore.get("stamina").asNumber(4.0));
    p.maxStamina = static_cast<float>(restore.get("maxStamina").asNumber(4.0));
    p.shards = static_cast<int>(restore.get("shards").asInt(0));
    p.downed = restore.get("downed").asBool(false);
    p.downedTimerMs = static_cast<float>(restore.get("downedTimerMs").asNumber(0.0));
    p.petId = restore.get("petId").asString(g_net.localPetId);
    p.activeSlot = static_cast<int>(restore.get("activeSlot").asInt(0));
    parseInventoryJson(restore.get("inventory"), p);
    parseStatusEffectsJson(restore.get("statusEffects"), p);
}

inline Json withoutProjectiles(const Json& st) {
    if (!st.isObject()) return st;
    Json out = Json::object();
    for (const auto& m : st.members()) {
        if (m.first != "projectiles") out.set(m.first, m.second);
    }
    return out;
}

} // namespace Net
