
#ifndef MCPSP_WORLD_LEVEL_GAME_OPTIONS_H
#define MCPSP_WORLD_LEVEL_GAME_OPTIONS_H

enum HostOption {
    HOST_FIRE_SPREADS    = 1 << 0,
    HOST_TNT             = 1 << 1,
    HOST_PRIVILEGES      = 1 << 2,
    HOST_DISABLE_SAVING  = 1 << 3,

    HOST_BEEN_IN_CREATIVE = 1 << 4,

    HOST_NO_PVP          = 1 << 5,
    HOST_NO_TRUST        = 1 << 6,
};

static const int HOST_OPTIONS_DEFAULT = HOST_FIRE_SPREADS | HOST_TNT;

enum GameRule {
    RULE_DAYLIGHT_CYCLE   = 1 << 0,
    RULE_KEEP_INVENTORY   = 1 << 1,
    RULE_MOB_SPAWNING     = 1 << 2,
    RULE_MOB_GRIEFING     = 1 << 3,
    RULE_MOB_LOOT         = 1 << 4,
    RULE_TILE_DROPS       = 1 << 5,
    RULE_NATURAL_REGEN    = 1 << 6,

    RULE_WEATHER_FIXED    = 1 << 7,
};

static const int GAME_RULES_DEFAULT = RULE_DAYLIGHT_CYCLE | RULE_MOB_SPAWNING | RULE_MOB_GRIEFING |
                                      RULE_MOB_LOOT | RULE_TILE_DROPS | RULE_NATURAL_REGEN;

bool gameOption(int hostOption);
bool gameRule(int rule);

void gameOptionSet(int hostOption, bool on);
void gameRuleSet(int rule, bool on);

typedef void (*GameOptionsPersist)(int hostOptions, int gameRules);
int gameOptionsBits(); int gameRulesBits();
void gameOptionsActivate(int hostOptions, int gameRules, GameOptionsPersist persist);

#endif
