
#include "world/level/game_options.h"

static int s_host  = HOST_OPTIONS_DEFAULT;
static int s_rules = GAME_RULES_DEFAULT;
static GameOptionsPersist s_persist = 0;

void gameOptionsActivate(int hostOptions, int gameRules, GameOptionsPersist persist) {
    s_host = hostOptions;
    s_rules = gameRules;
    s_persist = persist;
}

int gameOptionsBits() { return s_host; }
int gameRulesBits() { return s_rules; }
bool gameOption(int hostOption) { return (s_host & hostOption) != 0; }
bool gameRule(int rule) { return (s_rules & rule) != 0; }

void gameOptionSet(int hostOption, bool on) {
    const int was = s_host;
    if (on) s_host |= hostOption;
    else    s_host &= ~hostOption;
    if (s_host != was && s_persist) s_persist(s_host, s_rules);
}

void gameRuleSet(int rule, bool on) {
    const int was = s_rules;
    if (on) s_rules |= rule;
    else    s_rules &= ~rule;
    if (s_rules != was && s_persist) s_persist(s_host, s_rules);
}
