// Silah hash'i → ad. Hash'leri elle yazmak yerine isimden joaat ile
// hesaplıyoruz: tablo okunabilir kalıyor ve yanlış sabit riski yok.
#pragma once
#include <cstdint>
#include <unordered_map>

namespace game {

inline uint32_t Joaat(const char* s) {
    uint32_t h = 0;
    for (; *s; ++s) {
        uint32_t c = (uint32_t)(unsigned char)*s;
        if (c >= 'A' && c <= 'Z') c += 32;          // joaat küçük harf üstünden
        h += c;
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    h += h << 15;
    return h;
}

// Tek sütun: oyun içi model adı. Gösterimde "WEAPON_" öneki atılıyor.
inline const char* const* WeaponNames(int& count) {
    static const char* const kNames[] = {
        "WEAPON_UNARMED", "WEAPON_KNIFE", "WEAPON_NIGHTSTICK", "WEAPON_HAMMER",
        "WEAPON_BAT", "WEAPON_GOLFCLUB", "WEAPON_CROWBAR", "WEAPON_BOTTLE",
        "WEAPON_DAGGER", "WEAPON_HATCHET", "WEAPON_KNUCKLE", "WEAPON_MACHETE",
        "WEAPON_FLASHLIGHT", "WEAPON_SWITCHBLADE", "WEAPON_POOLCUE", "WEAPON_WRENCH",
        "WEAPON_BATTLEAXE", "WEAPON_STONE_HATCHET",

        "WEAPON_PISTOL", "WEAPON_PISTOL_MK2", "WEAPON_COMBATPISTOL", "WEAPON_APPISTOL",
        "WEAPON_STUNGUN", "WEAPON_PISTOL50", "WEAPON_SNSPISTOL", "WEAPON_SNSPISTOL_MK2",
        "WEAPON_HEAVYPISTOL", "WEAPON_VINTAGEPISTOL", "WEAPON_FLAREGUN",
        "WEAPON_MARKSMANPISTOL", "WEAPON_REVOLVER", "WEAPON_REVOLVER_MK2",
        "WEAPON_DOUBLEACTION", "WEAPON_RAYPISTOL", "WEAPON_CERAMICPISTOL",
        "WEAPON_NAVYREVOLVER", "WEAPON_GADGETPISTOL",

        "WEAPON_MICROSMG", "WEAPON_SMG", "WEAPON_SMG_MK2", "WEAPON_ASSAULTSMG",
        "WEAPON_COMBATPDW", "WEAPON_MACHINEPISTOL", "WEAPON_MINISMG", "WEAPON_RAYCARBINE",

        "WEAPON_PUMPSHOTGUN", "WEAPON_PUMPSHOTGUN_MK2", "WEAPON_SAWNOFFSHOTGUN",
        "WEAPON_ASSAULTSHOTGUN", "WEAPON_BULLPUPSHOTGUN", "WEAPON_MUSKET",
        "WEAPON_HEAVYSHOTGUN", "WEAPON_DBSHOTGUN", "WEAPON_AUTOSHOTGUN",
        "WEAPON_COMBATSHOTGUN",

        "WEAPON_ASSAULTRIFLE", "WEAPON_ASSAULTRIFLE_MK2", "WEAPON_CARBINERIFLE",
        "WEAPON_CARBINERIFLE_MK2", "WEAPON_ADVANCEDRIFLE", "WEAPON_SPECIALCARBINE",
        "WEAPON_SPECIALCARBINE_MK2", "WEAPON_BULLPUPRIFLE", "WEAPON_BULLPUPRIFLE_MK2",
        "WEAPON_COMPACTRIFLE", "WEAPON_MILITARYRIFLE", "WEAPON_HEAVYRIFLE",
        "WEAPON_TACTICALRIFLE",

        "WEAPON_MG", "WEAPON_COMBATMG", "WEAPON_COMBATMG_MK2", "WEAPON_GUSENBERG",

        "WEAPON_SNIPERRIFLE", "WEAPON_HEAVYSNIPER", "WEAPON_HEAVYSNIPER_MK2",
        "WEAPON_MARKSMANRIFLE", "WEAPON_MARKSMANRIFLE_MK2", "WEAPON_PRECISIONRIFLE",

        "WEAPON_RPG", "WEAPON_GRENADELAUNCHER", "WEAPON_GRENADELAUNCHER_SMOKE",
        "WEAPON_MINIGUN", "WEAPON_FIREWORK", "WEAPON_RAILGUN", "WEAPON_HOMINGLAUNCHER",
        "WEAPON_COMPACTLAUNCHER", "WEAPON_RAYMINIGUN", "WEAPON_EMPLAUNCHER",

        "WEAPON_GRENADE", "WEAPON_BZGAS", "WEAPON_MOLOTOV", "WEAPON_STICKYBOMB",
        "WEAPON_PROXMINE", "WEAPON_SNOWBALL", "WEAPON_PIPEBOMB", "WEAPON_BALL",
        "WEAPON_SMOKEGRENADE", "WEAPON_FLARE",

        "WEAPON_PETROLCAN", "WEAPON_FIREEXTINGUISHER", "WEAPON_HAZARDCAN",
        "WEAPON_FERTILIZERCAN",
    };
    count = (int)(sizeof(kNames) / sizeof(kNames[0]));
    return kNames;
}

// Bulunamazsa nullptr: tabloda yoksa veya pointer zinciri yanlış çözülmüşse
// çöp basmak yerine hiçbir şey yazmıyoruz.
inline const wchar_t* WeaponName(uint32_t hash) {
    if (!hash) return nullptr;

    static std::unordered_map<uint32_t, std::wstring> table;
    if (table.empty()) {
        int n = 0;
        const char* const* names = WeaponNames(n);
        for (int i = 0; i < n; ++i) {
            const char* s = names[i];
            const char* disp = s;
            if (strncmp(s, "WEAPON_", 7) == 0) disp = s + 7;
            std::wstring w;
            for (const char* p = disp; *p; ++p) w.push_back((wchar_t)(unsigned char)*p);
            table.emplace(Joaat(s), w);
        }
    }
    auto it = table.find(hash);
    return (it == table.end()) ? nullptr : it->second.c_str();
}

} // namespace game
