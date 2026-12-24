#pragma once
#include "pickup.hpp"

namespace guide {
constexpr PinStyle cardPin{0x50a12a3a,
                           hash("blip_collectible_card"),
                           0x707a120f,
                           true,
                           {0x111111, 0x64d4ff, 0x64d4ff, 0x888888},
                           {},
                           &cardSettings};
inline constexpr U cardsTitle = 0x61ae48b9;
inline constexpr PickupSet cardSets[] = {
    {0x37aacdeb, 0xe5767501}, // Hooker
    {0x625a514b, 0x890edb04}, // Corkers
    {0xa8f0c2a4, 0x23fc3538}, // N1N
    {0xeb907d34, 0xe2e74171}, // JOH
    {0x3cd75889, 0x049b927d}, // Eduni
    {0x391aba4a, 0x3efcd5c4}, // Manatees
    {0x9b43798c, 0xbf33a664}, // Ratface
    {0x9ec78382, 0xdd3ebb4b}, // Amhero
    {0x7022de09, 0xb8894625}, // Clubfutbol
    {0x9f5cb6bb, 0xa1a6f85b}, // Flamingos
    {0x5858c849, 0xdc30948a}, // Narcos
    {0xc8cbcef0, 0x582b8c82}, // Panic
    {0x407d0d25, 0x0253fd21}, // Wrath
    {0x22a9e522, 0xe4e490f6}, // Pounders
    {0xace19ade, 0xf72c9ac4}, // Penetrators
    {0xd1560387, 0xa20ea6bc}, // Swingers
    {0x55f2b609, 0x2d61a96f}, // Delights
    {0x9a753087, 0x0ace3cde}, // BY_Wrestling
};
bool cardPosition(U id, Position &pos);
} // namespace guide
