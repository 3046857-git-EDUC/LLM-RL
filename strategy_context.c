#include "strategy_context.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>


static int abs_int(int x) {
    return x < 0 ? -x : x;
}


static int distance_between(
    int r1,
    int c1,
    int r2,
    int c2
) {
    return abs_int(r1 - r2) + abs_int(c1 - c2);
}


/*
 * Check whether an entity lies inside the strategic observation area.
 *
 * We use the same x/y windows already configured for NMMO3 rather
 * than introducing a completely independent notion of locality.
 */
static int is_local(
    MMO* env,
    Entity* self,
    Entity* other
) {
    int dr = abs_int(self->r - other->r);
    int dc = abs_int(self->c - other->c);

    return dr <= env->y_window &&
           dc <= env->x_window;
}


/*
 * Fill the generic representation of an entity.
 */
static void fill_strategy_entity(
    StrategyEntity* dst,
    Entity* src,
    Entity* self,
    int id
) {
    memset(dst, 0, sizeof(StrategyEntity));

    dst->id = id;

    dst->type = src->type;

    dst->rel_r = src->r - self->r;
    dst->rel_c = src->c - self->c;

    dst->distance = distance_between(
        self->r,
        self->c,
        src->r,
        src->c
    );

    dst->comb_lvl = src->comb_lvl;
    dst->prof_lvl = src->prof_lvl;

    dst->hp = src->hp;
    dst->hp_max = src->hp_max;

    dst->element = src->element;

    dst->in_combat = src->in_combat;
    dst->ranged = src->ranged;

    dst->equipment_attack = src->equipment_attack;
    dst->equipment_defense = src->equipment_defense;

    dst->goal = src->goal;
}


/*
 * Build a strategic context for a single player.
 */
int build_strategy_context(
    MMO* env,
    int pid,
    StrategyContext* context
) {
    if (env == NULL || context == NULL) {
        return -1;
    }

    if (pid < 0 || pid >= env->num_agents) {
        return -1;
    }

    memset(context, 0, sizeof(StrategyContext));

    context->pid = pid;

    Entity* self = &env->players[pid];
    Reward* reward = &env->reward_struct[pid];


    /*
     * ============================================================
     * SELF STATE
     * ============================================================
     */

    context->self_r = self->r;
    context->self_c = self->c;

    context->self_comb_lvl = self->comb_lvl;
    context->self_prof_lvl = self->prof_lvl;

    context->self_hp = self->hp;
    context->self_hp_max = self->hp_max;

    context->self_gold = self->gold;

    context->self_in_combat = self->in_combat;

    context->self_equipment_attack =
        self->equipment_attack;

    context->self_equipment_defense =
        self->equipment_defense;

    context->self_wander_range =
        self->wander_range;

    context->self_ranged =
        self->ranged;

    context->self_goal =
        self->goal;


    /*
     * ============================================================
     * EQUIPMENT / INVENTORY
     * ============================================================
     */

    for (int i = 0; i < 5; i++) {
        context->equipment[i] =
            self->equipment[i];
    }

    for (int i = 0; i < 12; i++) {
        context->inventory[i] =
            self->inventory[i];

        context->is_equipped[i] =
            self->is_equipped[i];
    }


    /*
     * ============================================================
     * REWARD / PROGRESSION
     * ============================================================
     */

    context->reward_death =
        reward->death;

    context->reward_pioneer =
        reward->pioneer;

    context->reward_comb_lvl =
        reward->comb_lvl;

    context->reward_prof_lvl =
        reward->prof_lvl;

    context->reward_item_atk_lvl =
        reward->item_atk_lvl;

    context->reward_item_def_lvl =
        reward->item_def_lvl;

    context->reward_item_tool_lvl =
        reward->item_tool_lvl;

    context->reward_market_buy =
        reward->market_buy;

    context->reward_market_sell =
        reward->market_sell;


    /*
     * ============================================================
     * NEARBY PLAYERS
     * ============================================================
     */

    for (int i = 0; i < env->num_agents; i++) {

        if (i == pid) {
            continue;
        }

        Entity* other = &env->players[i];

        if (!is_local(env, self, other)) {
            continue;
        }

        if (
            context->num_players >=
            STRATEGY_CONTEXT_MAX_ENTITIES
        ) {
            break;
        }

        fill_strategy_entity(
            &context->players[
                context->num_players
            ],
            other,
            self,
            i
        );

        context->num_players++;
    }


    /*
     * ============================================================
     * NEARBY ENEMIES
     * ============================================================
     */

    for (int i = 0; i < env->num_enemies; i++) {

        Entity* enemy = &env->enemies[i];

        if (!is_local(env, self, enemy)) {
            continue;
        }

        if (
            context->num_enemies >=
            STRATEGY_CONTEXT_MAX_ENTITIES
        ) {
            break;
        }

        fill_strategy_entity(
            &context->enemies[
                context->num_enemies
            ],
            enemy,
            self,
            i
        );

        context->num_enemies++;
    }


    /*
     * ============================================================
     * NEARBY ITEMS / RESOURCES
     * ============================================================
     *
     * env->items contains the item ID at each map cell.
     */

    int resource_limit_reached = 0;
    for (
        int r = self->r - env->y_window;
        r <= self->r + env->y_window;
        r++
    ) {

        if (r < 0 || r >= env->height) {
            continue;
        }

        for (
            int c = self->c - env->x_window;
            c <= self->c + env->x_window;
            c++
        ) {

            if (c < 0 || c >= env->width) {
                continue;
            }

            int map_index =
                r * env->width + c;

            int item_id =
                env->items[map_index];

            if (item_id == I_NULL) {
                continue;
            }

            if (
                context->num_resources >=
                STRATEGY_CONTEXT_MAX_RESOURCES
            ) {
                resource_limit_reached = 1;
                break;
            }

            StrategyResource* resource =
                &context->resources[
                    context->num_resources
                ];

            memset(
                resource,
                0,
                sizeof(StrategyResource)
            );

            resource->item_id = item_id;

            /*
             * ITEMS is indexed by item ID.
             */
            if (
                item_id >= 0 &&
                item_id <
                    (MAX_TIERS + 1) * I_N + 1
            ) {
                resource->type =
                    ITEMS[item_id].type;

                resource->tier =
                    ITEMS[item_id].tier;
            }

            resource->rel_r =
                r - self->r;

            resource->rel_c =
                c - self->c;

            resource->distance =
                distance_between(
                    self->r,
                    self->c,
                    r,
                    c
                );

            context->num_resources++;
        }

        if (resource_limit_reached) {
            break;
        }
    }


    /*
     * ============================================================
     * MARKET
     * ============================================================
     */

    context->market_buys =
        env->market_buys;

    context->market_sells =
        env->market_sells;


    /*
     * ============================================================
     * SERIALIZATION
     * ============================================================
     */

    int offset = 0;

    offset += snprintf(
        context->text + offset,
        STRATEGY_CONTEXT_MAX - offset,

        "NMMO_STRATEGY_CONTEXT\n"
        "agent_id=%d\n"
        "tick=%d\n\n",

        pid,
        env->tick
    );


    /*
     * SELF
     */

    offset += snprintf(
        context->text + offset,
        STRATEGY_CONTEXT_MAX - offset,

        "SELF\n"
        "position=%d,%d\n"
        "combat_level=%d\n"
        "profession_level=%d\n"
        "hp=%d/%d\n"
        "gold=%d\n"
        "in_combat=%d\n"
        "equipment_attack=%d\n"
        "equipment_defense=%d\n"
        "wander_range=%d\n"
        "ranged=%d\n"
        "goal=%d\n\n",

        context->self_r,
        context->self_c,

        context->self_comb_lvl,
        context->self_prof_lvl,

        context->self_hp,
        context->self_hp_max,

        context->self_gold,

        context->self_in_combat,

        context->self_equipment_attack,
        context->self_equipment_defense,

        context->self_wander_range,

        context->self_ranged,

        context->self_goal
    );


    /*
     * EQUIPMENT
     */

    offset += snprintf(
        context->text + offset,
        STRATEGY_CONTEXT_MAX - offset,

        "EQUIPMENT\n"
        "slots="
    );

    for (int i = 0; i < 5; i++) {

        offset += snprintf(
            context->text + offset,
            STRATEGY_CONTEXT_MAX - offset,
            "%d%s",
            context->equipment[i],
            i == 4 ? "\n\n" : ","
        );
    }


    /*
     * INVENTORY
     */

    offset += snprintf(
        context->text + offset,
        STRATEGY_CONTEXT_MAX - offset,

        "INVENTORY\n"
        "items="
    );

    for (int i = 0; i < 12; i++) {

        offset += snprintf(
            context->text + offset,
            STRATEGY_CONTEXT_MAX - offset,
            "%d%s",
            context->inventory[i],
            i == 11 ? "\n" : ","
        );
    }


    /*
     * PROGRESSION
     */

    offset += snprintf(
        context->text + offset,
        STRATEGY_CONTEXT_MAX - offset,

        "\nPROGRESSION\n"
        "reward_death=%.2f\n"
        "reward_pioneer=%.2f\n"
        "reward_combat=%.2f\n"
        "reward_profession=%.2f\n"
        "reward_item_attack=%.2f\n"
        "reward_item_defense=%.2f\n"
        "reward_item_tool=%.2f\n"
        "reward_market_buy=%.2f\n"
        "reward_market_sell=%.2f\n\n",

        context->reward_death,
        context->reward_pioneer,
        context->reward_comb_lvl,
        context->reward_prof_lvl,
        context->reward_item_atk_lvl,
        context->reward_item_def_lvl,
        context->reward_item_tool_lvl,
        context->reward_market_buy,
        context->reward_market_sell
    );


    /*
     * NEARBY PLAYERS
     */

    offset += snprintf(
        context->text + offset,
        STRATEGY_CONTEXT_MAX - offset,

        "NEARBY_PLAYERS count=%d\n",
        context->num_players
    );

    for (int i = 0; i < context->num_players; i++) {

        StrategyEntity* e =
            &context->players[i];

        offset += snprintf(
            context->text + offset,
            STRATEGY_CONTEXT_MAX - offset,

            "player id=%d "
            "rel=(%d,%d) "
            "dist=%d "
            "combat=%d "
            "prof=%d "
            "hp=%d/%d "
            "element=%d "
            "combat_state=%d "
            "ranged=%d "
            "atk=%d "
            "def=%d "
            "goal=%d\n",

            e->id,

            e->rel_r,
            e->rel_c,

            e->distance,

            e->comb_lvl,
            e->prof_lvl,

            e->hp,
            e->hp_max,

            e->element,

            e->in_combat,

            e->ranged,

            e->equipment_attack,
            e->equipment_defense,

            e->goal
        );
    }


    /*
     * NEARBY ENEMIES
     */

    offset += snprintf(
        context->text + offset,
        STRATEGY_CONTEXT_MAX - offset,

        "\nNEARBY_ENEMIES count=%d\n",
        context->num_enemies
    );

    for (int i = 0; i < context->num_enemies; i++) {

        StrategyEntity* e =
            &context->enemies[i];

        offset += snprintf(
            context->text + offset,
            STRATEGY_CONTEXT_MAX - offset,

            "enemy id=%d "
            "rel=(%d,%d) "
            "dist=%d "
            "combat=%d "
            "hp=%d/%d "
            "element=%d "
            "combat_state=%d "
            "ranged=%d "
            "atk=%d "
            "def=%d "
            "goal=%d\n",

            e->id,

            e->rel_r,
            e->rel_c,

            e->distance,

            e->comb_lvl,

            e->hp,
            e->hp_max,

            e->element,

            e->in_combat,

            e->ranged,

            e->equipment_attack,
            e->equipment_defense,

            e->goal
        );
    }


    /*
     * RESOURCES / ITEMS
     */

    offset += snprintf(
        context->text + offset,
        STRATEGY_CONTEXT_MAX - offset,

        "\nNEARBY_ITEMS count=%d\n",
        context->num_resources
    );

    for (int i = 0; i < context->num_resources; i++) {

        StrategyResource* r =
            &context->resources[i];

        offset += snprintf(
            context->text + offset,
            STRATEGY_CONTEXT_MAX - offset,

            "item id=%d "
            "type=%d "
            "tier=%d "
            "rel=(%d,%d) "
            "dist=%d\n",

            r->item_id,
            r->type,
            r->tier,

            r->rel_r,
            r->rel_c,

            r->distance
        );
    }


    /*
     * MARKET
     */

    offset += snprintf(
        context->text + offset,
        STRATEGY_CONTEXT_MAX - offset,

        "\nMARKET\n"
        "buys=%d\n"
        "sells=%d\n",

        context->market_buys,
        context->market_sells
    );


    /*
     * Prevent accidental buffer overrun.
     */

    if (offset < 0) {
        context->text[0] = '\0';
        return -1;
    }

    if (offset >= STRATEGY_CONTEXT_MAX) {
        context->text[
            STRATEGY_CONTEXT_MAX - 1
        ] = '\0';

        return STRATEGY_CONTEXT_MAX - 1;
    }

    return offset;
}
