// Snd_StartRawVoice (snd): 114 instructions — the same pan formula as in Sfx_SetVolPitch: the original loads pan into a
// variable it later modifies and keeps a copy in t0; different register allocation of the constants in the loop and of
// l/r (s1/s3)
// Snd_StartRawVoice (snd): 114 інструкцій — та сама формула панорами, що й у Sfx_SetVolPitch: оригінал завантажує pan у
// змінну, яку потім змінює, а копію тримає в t0; інший розподіл регістрів констант у циклі й l/r (s1/s3)
u32 Snd_StartRawVoice(s32 rev, SfxParams* p, s32 addr) {
    u32 h = 0;
    s32 pan;
    s32 raw;
    s32 v;
    s32 d;
    s32 t;
    s32 l;
    s32 r;
    SndChan* c;
    s32 i;

    if (D_800D69F4[0] == 0) {
        pan = p->pan;
        raw = pan;
        if (pan > 128) {
            pan = 256 - pan;
        }
        v = p->vol << 7;
        d = ((pan - 64) * v) >> 6;
        t = (v - (d & ((-d) >> 31))) ^ (raw >> 31);
        if (raw > 128) {
            t = -t;
        }
        l = t;
        r = v + (d & (d >> 31));
    } else {
        r = l = p->vol << 7;
    }
    c = Snd_AllocVoice(1);
    if (c != NULL) {
        h = (c->voice << 27) + (c->handle & 0x7FFFFFF);
        c->sample = NULL;
        for (i = 0; i < 3; i++) {
            if (gSnd.unk1C[i].unk0 == 0) {
                gSnd.unk1C[i].unk0 = 1;
                gSnd.unk1C[i].handle = h;
                gSnd.unk1C[i].s.spuAddr = addr;
                gSnd.unk1C[i].s.vol = 0x7F;
                gSnd.unk1C[i].s.pad1 = 0x7F;
                if (rev) {
                    gSnd.unk1C[i].s.adsr1 = 0xB9FF;
                } else {
                    gSnd.unk1C[i].s.adsr1 = 0x98FF;
                }
                gSnd.unk1C[i].s.adsr2 = 0x5FCE;
                c->sample = &gSnd.unk1C[i].s;
                break;
            }
        }
        if (c->sample == NULL) {
            Snd_ReleaseVoice(c);
            h = 0;
        } else {
            c->pitch = p->pitch;
            c->volL = l;
            c->volR = r;
            SpuSetReverbVoice(0, 1 << c->voice);
        }
    }
    return h;
}
