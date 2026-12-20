// 8 differences, only registers: the original keeps the gApproachCfg base in s1 and %hi(gGameState) in s2 (the other way
// round here). Needs u8 unk39 in GameState (lbu). Permuter found nothing better in 10 min.
// Did not help (2026-10-30): a local copy of gPlayer1Racer (8 or 85), other orders of the addends of d (118–121), d in
// two assignments (10). Semantics verified against Ghidra (clearing the already cleared bit 0x80000 — as in the
// original)
// Movement of player gPlayer1Racer at the start: distance to the line (gApproachCfg.dist and gCheckpoints[unk39 - 1].pos
// minus 0x170). Far — force from profile 0x45 and 0x22C+0xE0 and a step via Vec3_AddScaledS along 0x154; close — force
// 0, step by 0x134, bit 18 in 0x230, resetting 0x394/0x398; for two players and slow movement — Player_OnCrashEvent(0)
// 8 розбіжностей, лише регістри: базу gApproachCfg оригінал тримає в s1, а %hi(gGameState) — у s2 (тут навпаки). Потребує
// u8 unk39 у GameState (lbu). Permuter за 10 хв кращого не знайшов.
// Не допомогли (2026-10-30): локальна копія gPlayer1Racer (8 або 85), інші порядки доданків d (118–121), d двома
// присвоєннями (10). Семантику звірено з Ghidra (зняття вже знятого біта 0x80000 — як в оригіналі)
// Рух гравця gPlayer1Racer на старті: відстань до рубежу (gApproachCfg.dist і gCheckpoints[unk39 - 1].pos мінус 0x170).
// Далеко — сила з профілю 0x45 і 0x22C+0xE0 та крок через Vec3_AddScaledS уздовж 0x154; близько — сила 0, крок за
// 0x134, біт 18 у 0x230, скидання 0x394/0x398; для двох гравців і повільного руху — Player_OnCrashEvent(0)

#define RR ((u8*)gPlayer1Racer)

void Player1_StepApproach(void) {
    s32 d = (gApproachCfg.dist << 16) - *(s32*)(RR + 0x170) + (gCheckpoints[gGameState->unk39 - 1].pos << 16);

    if (d > 0xA0000) {
        *(s32*)(RR + 0x39C) = (*(u8**)(RR + 0x43C))[0x45] * *(s32*)(*(u8**)(RR + 0x22C) + 0xE0) / 128;
        if (d > 0x280000) {
            Vec3_AddScaledS((s32*)(*(u8**)(RR + 0x154) + 0x14), (s16*)(*(u8**)(RR + 0x154) + 0xE), 0x280000, (s32*)(RR + 0x370));
        } else {
            Vec3_AddScaledS((s32*)(*(u8**)(RR + 0x154) + 0x14), (s16*)(*(u8**)(RR + 0x154) + 0xE), d, (s32*)(RR + 0x370));
            Vec3_AddScaledS((s32*)(RR + 0x370), (s16*)(*(u8**)(RR + 0x154) + 2), gApproachCfg.push << 16, (s32*)(RR + 0x370));
        }
    } else {
        *(s32*)(RR + 0x39C) = 0;
        Vec3_AddScaledS((s32*)(RR + 0x1F8), (s16*)(RR + 0x1C2), *(s32*)(RR + 0x134) << 3, (s32*)(RR + 0x370));
        *(u32*)(RR + 0x230) |= 0x40000;
        if (!(*(u32*)(RR + 0x234) & 0x80000)) {
            *(s32*)(RR + 0x394) = 0;
            *(s32*)(RR + 0x398) = 0;
            *(u32*)(RR + 0x234) &= ~0x80000;
        }
        if (gGameState->unk39 == 2 && *(s32*)(RR + 0x1E0) < 0x8000) {
            u8* m = *(u8**)(RR + 0x358);
            u8* e = m + ((s8)m[0x3B2] - 1) * 8;

            if (*(u16*)(e + 0x3BC) == 0) {
                Player_OnCrashEvent(0);
            }
        }
    }
}
#undef RR
