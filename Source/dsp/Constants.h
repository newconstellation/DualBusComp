#pragma once

namespace dbc
{
    // Level faders use this floor as -inf.
    inline constexpr float levelFloorDb = -60.0f;

    // Sidechain filter ends that mean "off".
    inline constexpr float hpfOffHz = 20.0f;
    inline constexpr float lpfOffHz = 20000.0f;
}
