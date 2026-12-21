/* Native dialogue choices for game data 1317040 and 1326332. Keep these IDs in sync with
 * wardrobe-talk/mod/src/mod.lua. The option identifies a menu selection.
 * A greeting, farewell or body-text tag is not a wardrobe request. */
#ifndef LV_TALK_ROSTER_H
#define LV_TALK_ROSTER_H
#include <stdint.h>

static const struct { uint32_t npc, preset, option; } lv_talk_roster[] = {
    {210448717u, 4169246000u, 3236911867u}, /* Hugo Vanderhall */
    {1095951179u, 3561247617u, 3270467105u}, /* Loraine Crim */
    {1497472537u, 2866872227u, 3169801391u}, /* Oscar Godwin */
    {1551167056u, 2621127322u, 3203356629u}, /* Marianne Reed */
    {1779249664u, 2901066011u, 3102690915u}, /* Ramone Jones */
    {2051296717u, 795759725u, 2783916154u}, /* Gabrielle Fairburn */
    {2228043345u, 816646701u, 3136246153u}, /* Kaori Conway */
    {2327016443u, 2267497631u, 3035580439u}, /* Anton Godwin */
    {2797365275u, 1416075024u, 3069135677u}, /* Mei-Yin Chen */
    {2884455235u, 3659317138u, 2968469963u}, /* Robert Gibson */
    {3851040981u, 2729073285u, 3002025201u}, /* Gunther Galeforth */
    {3865858997u, 1011044992u, 2767138535u}, /* Hannah Reed */
    {4192796482u, 2684991466u, 2901359487u}, /* Captain Melville Fontane */
};

#endif
