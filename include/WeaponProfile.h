#pragma once
#include <array>

enum class WeaponStyle { Standard, Nickel, Brass };

struct WeaponVisualConfig {
    WeaponStyle style = WeaponStyle::Standard;
    const char* name = "standard";
};

struct WeaponProfile {
    WeaponVisualConfig visual;
    float cooldown, recovery;
};

inline WeaponProfile weaponProfile(int appearance, bool playerSide) {
    constexpr WeaponProfile standard{{WeaponStyle::Standard, "standard"}, .18f, 1.f};
    constexpr WeaponProfile nickel{{WeaponStyle::Nickel, "nickel"}, .17f, .87f};
    constexpr WeaponProfile brass{{WeaponStyle::Brass, "brass"}, .21f, 1.09f};
    constexpr std::array<WeaponProfile,9> opponents{
        standard,nickel,brass,nickel,standard,nickel,standard,standard,brass
    };
    if (playerSide || appearance<1 || appearance>int(opponents.size())) return standard;
    return opponents[appearance-1];
}
