#pragma once
#include "collectibles.hpp"

namespace guide {
// Model seeds from PengVIn Kerosene's object list. No location data.
struct Seed {
  const char *name;
  Kind kind;
};
struct Model {
  Word key;
  Kind kind;
};
inline constexpr Model seeds[] = {
    {0x0a2037428300105aULL /* prop_am_card_hooker_kalvyn_reg_01a */, Card},
    {0xd9d012062652b24dULL /* prop_am_card_pound_maivia_silver_01a */, Card},
    {0xa53c422ce627db1dULL /* prop_am_card_swing_velasco_silver_01a */, Card},
    {0x8e582b20da22d326ULL /* prop_am_magazine_artisan_03a */, Magazine},
    {0x09f5f6e80664db46ULL /* prop_am_magazine_artisan_04a */, Magazine},
    {0x071a5629074b41b1ULL /* prop_am_magazine_auto_05a */, Magazine},
    {0x02ba8bdee2666624ULL /* prop_am_magazine_erotic_01a */, Magazine},
    {0x26ac27fbc8c66c18ULL /* prop_am_magazine_erotic_03a */, Magazine},
    {0xe9d694771e0a9af6ULL /* prop_am_magazine_fashion_01b */, Magazine},
    {0xb53eda2eaf6e489bULL /* prop_am_magazine_fashion_02a */, Magazine},
    {0x57d756195674f1dfULL /* prop_am_magazine_gossip_02a */, Magazine},
    {0x045f05dab940d6b1ULL /* prop_am_magazine_hunting_01a */, Magazine},
    {0x7a0c21963932f475ULL /* prop_am_magazine_sport_01a */, Magazine},
    {0x85565995a2f15645ULL /* prop_am_card_clbfut_florence_dypink_01a */, Card},
    {0x9b2ca7837e2c71b0ULL /* prop_am_card_cork_larios_silver_01a */, Card},
    {0x04732d19f16f6d95ULL /* prop_am_card_eduni_fornicator_ltblue_01a */,
     Card},
    {0xe6ccc67796afa20dULL /* prop_am_card_hero_flamer_red_01a */, Card},
    {0xe44762ce9fb42999ULL /* prop_am_card_hooker_braelynne_gold_01a */, Card},
    {0x88c2779897557fd5ULL /* prop_am_card_joh_malena_pink_01a */, Card},
    {0x1eae25f531607b3aULL /* prop_am_card_joh_monalisa_gold_01a */, Card},
    {0x92523708208e605cULL /* prop_am_card_mana_marcus_reg_01a */, Card},
    {0x330de6c9bd1b2420ULL /* prop_am_card_mana_taufua_silver_01a */, Card},
    {0x261f0aab0f7464b4ULL /* prop_am_card_narcos_powers_reg_01a */, Card},
    {0x021b9d5a75533283ULL /* prop_am_card_narcos_roncevic_reg_01a */, Card},
    {0xae6da89858028a8fULL /* prop_am_card_panic_robinson_reg_01a */, Card},
    {0x6314bfafe14fa6c0ULL /* prop_am_card_pene_rodriguez_reg_01a */, Card},
    {0x43076876e53ceed9ULL /* prop_am_card_pound_apa_deepred_01a */, Card},
    {0xe21b5a6273b00028ULL /* prop_am_card_pound_apa_yellow_01a */, Card},
    {0xf7760a55ccf83902ULL /* prop_am_card_rtfce_ratster_maroon_01a */, Card},
    {0x3781096466a4bfabULL /* prop_am_card_swing_delgado_reg_01a */, Card},
    {0x47da5a672c0fdde0ULL /* prop_am_magazine_artisan_01a */, Magazine},
    {0xa6f90151b4af89ddULL /* prop_am_magazine_artisan_02a */, Magazine},
    {0xc36f837114fbeb19ULL /* prop_am_magazine_artisan_03b */, Magazine},
    {0x8e9fe7e68ea3c5e3ULL /* prop_am_magazine_auto_01a */, Magazine},
    {0xdd6036871f1084f5ULL /* prop_am_magazine_erotic_01b */, Magazine},
    {0xd31ad78b75479b2fULL /* prop_am_magazine_erotic_01c */, Magazine},
    {0xaffd564b073a87ecULL /* prop_am_magazine_erotic_02b */, Magazine},
    {0xcbbb219e763a770dULL /* prop_am_magazine_erotic_03b */, Magazine},
    {0x66c634dbc12431faULL /* prop_am_magazine_erotic_04a */, Magazine},
    {0x6089a743a12f24dfULL /* prop_am_magazine_erotic_04c */, Magazine},
    {0xc0ec4af39336a947ULL /* prop_am_magazine_erotic_05a */, Magazine},
    {0xe1b5674c1a12c907ULL /* prop_am_magazine_erotic_05b */, Magazine},
    {0xda108000fd1787a3ULL /* prop_am_magazine_erotic_06d */, Magazine},
    {0x4b2d99ce39436cfbULL /* prop_am_magazine_erotic_07a */, Magazine},
    {0x8ce3d0ba6e2ca485ULL /* prop_am_magazine_fashion_01a */, Magazine},
    {0x2e9f1caec90bd668ULL /* prop_am_magazine_fashion_02b */, Magazine},
    {0x76fac89c36b54aa5ULL /* prop_am_magazine_gossip_01a */, Magazine},
    {0xb68feea6a1328b80ULL /* prop_am_magazine_hunting_01b */, Magazine},
    {0x19f1167427755e28ULL /* prop_am_magazine_motorbike_01a */, Magazine},
    {0x0255fbc8b8346ba6ULL /* prop_am_magazine_property_01a */, Magazine},
    {0x91310e8713b44abcULL /* prop_am_magazine_wellness_01a */, Magazine},
    {0x1ccaefe75917b1c7ULL /* prop_am_magazine_wellness_01b */, Magazine},
    {0xe6fa369264867aa8ULL /* prop_am_collect_meteorite_alien_01a */, Meteor},

};

} // namespace guide
