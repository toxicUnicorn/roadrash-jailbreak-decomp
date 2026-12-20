// func_8005DBB8 (I): ~38 instructions — the original masks the type (andi 0xFF) after storing the byte, even though the
// values are constants 0/1/2 (it seems the variable could be uninitialized on some path), and puts `m = 3` before
// computing c*3; the rest is a shift because of that
// 2026-12-13: tried the type via s32 and u8 type = t (23 in the quick estimate, no andi), ternaries and if/else for the
// type (47) — GCC knows the value is 0–2 and does not mask; andi in the original points to a value of unknown range —
// 38
// func_8005DBB8 (I): ~38 інструкцій — оригінал маскує тип (andi 0xFF) після запису байта, хоча значення — сталі 0/1/2
// (схоже, змінна могла бути неініціалізованою на якомусь шляху), і ставить `m = 3` перед обчисленням c*3; решта — зсув
// через це
// 2026-12-13: спробувано тип через s32 і u8 type = t (23 у швидкій оцінці, без andi), тернарні й if/else для типу (47)
// — GCC знає, що значення 0–2, і не маскує; andi в оригіналі вказує на значення невідомого діапазону — 38
typedef struct {
    /* 0x00 */ u8 pad0[0xA];
    /* 0x0A */ s8 unkA;
    /* 0x0B */ u8 padB[0x24 - 0xB];
} Sel24;

s32 func_8005DBB8(u8* p) {
    s32 n = gPlayerPalSlot;
    u8* data;
    u8* q;
    s32 i;
    s32 j;
    s32 k;
    u8 t;
    s32 c;
    s32 m;

    gPlayerPals[1][3] = 0xFF;
    gPlayerPals[0][3] = 0xFF;
    data = p + 0x14;
    for (i = 0; i < gGameState->numPlayers; i++) {
        k = gGameState->unk48[i];
        t = 0;
        if (k >= 9) {
            t = (u32)(k - 9) < 9 ? 1 : 2;
        }
        gPlayerPals[i][0] = t;
        if (t != 2) {
            c = gGameState->numPlayers == 2 ? i : ((Sel24*)gPlayerRecs)[i].unkA;
            m = 3;
            if (t == 1) {
                q = data + ((c * 3 * 2 + m) << 8);
            } else {
                q = data + (c * 3 << 9);
            }
            for (j = 0; j < m; j++) {
                VramRow_Upload((u32*)q, n);
                n++;
                q += 0x100;
            }
            gPlayerPals[i][0] = t;
            gPlayerPals[i][1] = c;
            gPlayerPals[i][2] = m;
            gPlayerPals[i][3] = n - m;
        }
        gPlayerPalSlot = n;
    }
    for (j = 0, q = data + 0x1200, n = 0x2B; j < 3; j++) {
        VramRow_Upload((u32*)q, n);
        n++;
        q += 0x100;
    }
    return 0;
}
