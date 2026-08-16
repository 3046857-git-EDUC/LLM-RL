#ifndef STRATEGY_CONTEXT_H
#define STRATEGY_CONTEXT_H

#include "nmmo3.h"

#define STRATEGY_CONTEXT_MAX 16384
#define STRATEGY_CONTEXT_MAX_ENTITIES 32
#define STRATEGY_CONTEXT_MAX_RESOURCES 32

typedef struct {
    int id;

    int type;

    int rel_r;
    int rel_c;
    int distance;

    int comb_lvl;
    int prof_lvl;

    int hp;
    int hp_max;

    int element;

    int in_combat;
    int ranged;

    int equipment_attack;
    int equipment_defense;

    int goal;
} StrategyEntity;


typedef struct {
    int item_id;
    int type;
    int tier;

    int rel_r;
    int rel_c;
    int distance;
} StrategyResource;


typedef struct {
    int pid;

    /*
     * ------------------------------------------------------------
     * SELF
     * ------------------------------------------------------------
     */

    int self_r;
    int self_c;

    int self_comb_lvl;
    int self_prof_lvl;

    int self_hp;
    int self_hp_max;

    int self_gold;

    int self_in_combat;

    int self_equipment_attack;
    int self_equipment_defense;

    int self_wander_range;
    int self_ranged;
    int self_goal;

    /*
     * ------------------------------------------------------------
     * SELF EQUIPMENT / INVENTORY
     * ------------------------------------------------------------
     */

    int equipment[5];
    int inventory[12];
    int is_equipped[12];

    /*
     * ------------------------------------------------------------
     * PROGRESSION / REWARD
     * ------------------------------------------------------------
     */

    float reward_death;
    float reward_pioneer;
    float reward_comb_lvl;
    float reward_prof_lvl;
    float reward_item_atk_lvl;
    float reward_item_def_lvl;
    float reward_item_tool_lvl;
    float reward_market_buy;
    float reward_market_sell;

    /*
     * ------------------------------------------------------------
     * LOCAL ENTITIES
     * ------------------------------------------------------------
     */

    int num_players;
    int num_enemies;

    StrategyEntity players[STRATEGY_CONTEXT_MAX_ENTITIES];
    StrategyEntity enemies[STRATEGY_CONTEXT_MAX_ENTITIES];

    /*
     * ------------------------------------------------------------
     * LOCAL RESOURCES / ITEMS
     * ------------------------------------------------------------
     */

    int num_resources;

    StrategyResource resources[STRATEGY_CONTEXT_MAX_RESOURCES];

    /*
     * ------------------------------------------------------------
     * MARKET
     * ------------------------------------------------------------
     */

    int market_buys;
    int market_sells;

    /*
     * ------------------------------------------------------------
     * SERIALIZED LLM CONTEXT
     * ------------------------------------------------------------
     */

    char text[STRATEGY_CONTEXT_MAX];

} StrategyContext;


/*
 * Build a decision-relevant strategic context for one NMMO agent.
 *
 * This intentionally does NOT reproduce the complete RL observation.
 * It extracts state that may help a language model reason about
 * tactical and strategic decisions.
 */
int build_strategy_context(
    MMO* env,
    int pid,
    StrategyContext* context
);


#endif
