#!/bin/sh
# Pulls the real Shop code out of source/main.c for the PC preview
M=${1:-source/main.c}; O=${2:-/tmp/ups}
grep -E "^#define (START_BACKPACK|DMG_SCALE|CRIT_MULT|PLAYER_SPEED|WALK_SPEED_MAX|UPGRADE_[A-Z_]+|POTION_FRAMES|CART_BASE_PCT|CHEST_FLOOR_PCT|MONEY_CAP) " "$M" > "$O/shop_defs.inc"
sed -n '/^enum { UP_PACK/,/^\/\/  Potions/p' "$M" | sed '$d' | sed '$d' > "$O/shop_ups.inc"
sed -n '/^static long long upgradeCost/,/^static void setToast/p' "$M" | sed '$d' > "$O/shop_cost.inc"
sed -n "/^\/\/ ---- The Shop's tabs/,/^static bool canCraft(int id)/p" "$M" | sed '$d' > "$O/shop_tabs.inc"
sed -n '/^\/\/ ---- Shop look/,/^\/\/ Shop tool icons/p' "$M" | sed '$d' > "$O/shop_look.inc"
sed -n '/^static void drawShopBody/,/^static void drawShop(void)/p' "$M" | sed '$d' > "$O/shop_body.inc"
wc -l "$O"/shop_*.inc
