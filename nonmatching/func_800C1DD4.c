// Player_PickTarget (G): ~98 differences, most of them a one-instruction shift. 1) In the r+0x440 == 0 branch the original
// after `sh v0,0x12(sp)` re-reads q[1] (`lhu a0,0x12(sp)`) and stores it once more — GCC substitutes a register here.
// 2) Different registers in the approximate distance (as in SlotQueue_PushByDist).
// 2026-10-30: `q[1] = flag ? id : (u16)q[1];` (self-assignment) gives 83 instead of 98, but it is a trick — not taken.
// Swapping a/b via a separate variable for the smaller one per Ghidra and u16 q[2] — no change. The re-read is probably
// due to zero_extend (lhu) of a value from an s32 call
// Player_PickTarget (G): ~98 розбіжностей, більшість — зсув на одну інструкцію. 1) У гілці r+0x440 == 0 оригінал після `sh
// v0,0x12(sp)` перечитує q[1] (`lhu a0,0x12(sp)`) і записує ще раз — GCC тут підставляє регістр.
// 2) Інші регістри в наближеній відстані (як у SlotQueue_PushByDist).
// 2026-10-30: `q[1] = flag ? id : (u16)q[1];` (присвоєння самому собі) дає 83 замість 98, але це штучний прийом — не
// взято. Обмін a/b через окрему змінну для меншого за Ghidra і u16 q[2] — без змін. Повторне читання, мабуть, через
// zero_extend (lhu) значення з s32-виклику
s32 Grid_FindNearest(u8* p, s32 mask);

void Player_PickTarget(u8* r) {
    u8* s = *(u8**)(r + 0x43C);
    u8* o = NULL;
    s16 q[2];
    HitHist* h;
    s32 k;
    s32 a;
    s32 b;
    s32 t;

    if (*(s32*)(s + 0x28) != 0 || s[0x27] >= 0xF8) {
        return;
    }
    q[0] = 0x10;
    if (*(s32*)(r + 0x440) == 0) {
        q[1] = Grid_FindNearest(*(u8**)(r + 0x358) + 0xAC, 1);
        if (*(u32*)(*(u8**)(r + 0x354) + 0x228) & 0x800000) {
            q[1] = *(u16*)(*(u8**)(r + 0x358) + 0xAC);
        }
    } else if (((*(u8**)(r + 0x354))[0x23C] & 0x10) && (*(u32*)(*(u8**)(r + 0x354) + 0x228) & 0x800000)) {
        q[1] = *(u16*)(*(u8**)(r + 0x358) + 0xAC);
    } else {
        k = *(u16*)(r + 0xAC);
        if (gLastAttacker[k] != 0xE0 && gGameState->frame - 0x3B < gLastAttackFrame[k]) {
            o = (u8*)&gRacerTbl[gLastAttacker[k]];
            a = *(s32*)(r + 0x1F8) - *(s32*)(o + 0x1F8);
            b = *(s32*)(r + 0x200) - *(s32*)(o + 0x200);
            a = ABS(a >> 16);
            b = ABS(b >> 16);
            if (a < b) {
                t = a;
                a = b;
                b = t;
            }
            t = b + (b >> 1);
            if (a - (a >> 5) - (a >> 7) + (t >> 2) + (t >> 6) >= 2) {
                o = NULL;
            }
        }
        if (o == NULL) {
            q[1] = Grid_FindNearest(r + 0xAC, 1);
        } else {
            q[1] = gLastAttacker[*(u16*)(r + 0xAC)];
        }
    }
    h = (HitHist*)(r + 0x3BC) + (s8)r[0x3B2] - 1;
    if (h->type != 0x10 || h->id != (u16)q[1]) {
        HitHist_Push(q, 2, (Racer*)r);
    }
}
