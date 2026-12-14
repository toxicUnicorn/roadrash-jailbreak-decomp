// SpuStrm_NextBlock (spustrm, 2026-10-28, from Ghidra): 10 differing instructions of 93 — in the original the gSpuStrm
// address is in two registers (s1 for the first checks and numBufs/bufSize, a copy s0 via move in the bnez slot for the
// rest); ours keeps it in one. Tried pointer s in various places and direct accesses; permuter (6 min) gave only hacks
// with empty ifs
// SpuStrm_NextBlock (spustrm, 2026-10-28, з Ghidra): 10 розбіжних інструкцій з 93 — в оригіналі адреса gSpuStrm у двох
// регістрах (s1 для перших перевірок і numBufs/bufSize, копія s0 з move у слоті bnez для решти); у нас — в одному.
// Пробував покажчик s у різних місцях і прямі звертання; permuter (6 хв) дав лише хаки з порожніми if
void SpuStrm_XferDone(void);

// Next stream block: on the last buffer disables the IRQ and sets unk3; for channel 0 decrements counter unk40. Sets
// the ADPCM loop flags (1 — last block, 2 — intermediate, 0 — first) and transfers channel buffer unkC to the SPU (on
// block unk48 with stream unk0 — without the first 0x40 bytes) with callback SpuStrm_XferDone
// Наступний блок потоку: на останньому буфері вимикає IRQ і ставить unk3; для каналу 0 зменшує лічильник unk40. Ставить
// прапорці циклу ADPCM (1 — останній блок, 2 — проміжний, 0 — перший) і пересилає буфер каналу unkC у SPU (на блоці
// unk48 з потоком unk0 — без перших 0x40 байтів) з колбеком SpuStrm_XferDone
void SpuStrm_NextBlock(void) {
    s32 i = gSpuStrm.unkC;
    Unk7548* s = &gSpuStrm;
    SpuXfer x;
    s32 mode;

    gSpuStrm.unk58 = 0;
    if (i == 0 && (gSpuStrm.ch[0].unkC == 0 || gSpuStrm.unk40 == 0)) {
        return;
    }
    if (s->unk40 == s->numBufs) {
        SpuStrm_DisableIRQ();
        s->unk3 = 1;
    }
    if (i == 0) {
        s->unk40--;
    }
    mode = 0;
    if (s->unk44 != 0) {
        mode = 2;
        if (s->unk44 == (gSpuStrm.numBufs - 1) * gSpuStrm.bufSize) {
            mode = 1;
        }
    }
    Adpcm_SetLoopFlags((u8*)gSpuStrm.ch[i].unkC, mode);
    x.spuAddr = gSpuStrm.ch[i].spuAddr + gSpuStrm.unk44;
    x.size = gSpuStrm.bufSize;
    x.buf = (u8*)gSpuStrm.ch[i].unkC;
    if (gSpuStrm.unk0 != 0 && gSpuStrm.unk48 == gSpuStrm.unk44) {
        x.spuAddr += 0x40;
        x.size -= 0x40;
        x.buf += 0x40;
    }
    x.cb = (void (*)(s32))SpuStrm_XferDone;
    x.cbArg = 0;
    x.dir = 1;
    Spu_QueueTransfer(&x, 0);
}
