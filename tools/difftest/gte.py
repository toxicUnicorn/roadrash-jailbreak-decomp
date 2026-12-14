"""PS1 GTE (COP2) for Unicorn: register transfers (mfc2/cfc2/mtc2/ctc2/lwc2/swc2) and commands.

Based on the psx-spx spec (GTE) and Mednafen psx/gte.cpp. Unicorn has no COP2: every such instruction raises an
exception; the hook_intr handler executes it here and moves pc to the next instruction.

GTE (COP2) PS1 для Unicorn: передачі регістрів (mfc2/cfc2/mtc2/ctc2/lwc2/swc2) і команди.

За специфікацією psx-spx (GTE) і Mednafen psx/gte.cpp. Unicorn не має COP2: кожна така інструкція дає виняток,
обробник hook_intr виконує її тут і переводить pc на наступну інструкцію.
"""
from unicorn.mips_const import UC_MIPS_REG_PC

REGN = [getattr(__import__('unicorn.mips_const', fromlist=['x']), f'UC_MIPS_REG_{i}') for i in range(32)]

UNR_TABLE = [max(0, (0x40000 // (i + 0x100) + 1) // 2 - 0x101) for i in range(0x101)]


def s16(x):
    x &= 0xFFFF
    return x - 0x10000 if x & 0x8000 else x


def s32(x):
    x &= 0xFFFFFFFF
    return x - 0x100000000 if x & 0x80000000 else x


class GTE:
    def __init__(self):
        self.d = [0] * 32 # data registers (raw 32-bit values) / регістри даних (сирі 32-бітні значення)
        self.c = [0] * 32 # control registers / керувальні регістри
        self.flag = 0
        self.error = None

    # --- reading / writing data registers, taking the quirks into account ---
    # --- читання / запис регістрів даних з урахуванням особливостей ---
    def read_data(self, r):
        d = self.d
        if r in (1, 3, 5, 8, 9, 10, 11):
            return s16(d[r]) & 0xFFFFFFFF
        if r in (7, 16, 17, 18, 19):
            return d[r] & 0xFFFF
        if r == 15:
            return d[14]
        if r in (28, 29):
            def c5(x):
                return max(0, min(0x1F, s16(x) >> 7))
            return c5(d[9]) | (c5(d[10]) << 5) | (c5(d[11]) << 10)
        if r == 31:
            return self.lzcr()
        return d[r] & 0xFFFFFFFF

    def lzcr(self):
        v = self.d[30] & 0xFFFFFFFF
        if v & 0x80000000:
            v = (~v) & 0xFFFFFFFF
        n = 0
        while n < 32 and not (v & (0x80000000 >> n)):
            n += 1
        return n

    def write_data(self, r, v):
        v &= 0xFFFFFFFF
        d = self.d
        if r == 15:
            d[12], d[13], d[14] = d[13], d[14], v
            return
        if r == 28:
            d[9] = (v & 0x1F) << 7
            d[10] = ((v >> 5) & 0x1F) << 7
            d[11] = ((v >> 10) & 0x1F) << 7
            d[28] = v & 0x7FFF
            return
        if r in (29, 31):
            return
        d[r] = v

    def read_ctrl(self, r):
        v = self.c[r] & 0xFFFFFFFF
        if r in (4, 12, 20, 26, 27, 29, 30):
            return s16(v) & 0xFFFFFFFF
        if r == 31:
            f = self.flag & 0x7FFFF000
            if f & 0x7F87E000:
                f |= 0x80000000
            return f
        return v

    def write_ctrl(self, r, v):
        v &= 0xFFFFFFFF
        if r == 31:
            self.flag = v & 0x7FFFF000
        else:
            self.c[r] = v

    # --- helpers ---
    # --- допоміжні ---
    def V(self, i):
        d = self.d
        if i == 3:
            return [s16(d[9]), s16(d[10]), s16(d[11])]
        return [s16(d[i * 2]), s16(d[i * 2] >> 16), s16(d[i * 2 + 1])]

    def mat(self, which):
        c = self.c
        if which == 3: # «broken» matrix / «зламана» матриця
            r = self.d[6]
            R, G, B = (r & 0xFF) << 4, ((r >> 8) & 0xFF) << 4, ((r >> 16) & 0xFF) << 4
            return [[-R, R, s16(self.d[8])], [s16(c[1]), s16(c[1]), s16(c[1])], [s16(c[2]), s16(c[2]), s16(c[2])]]
        b = [0, 8, 16][which]
        m = [s16(c[b]), s16(c[b] >> 16), s16(c[b + 1]), s16(c[b + 1] >> 16), s16(c[b + 2]), s16(c[b + 2] >> 16),
             s16(c[b + 3]), s16(c[b + 3] >> 16), s16(c[b + 4])]
        return [m[0:3], m[3:6], m[6:9]]

    def tr(self, which):
        c = self.c
        if which == 3:
            return [0, 0, 0]
        b = [5, 13, 21][which]
        return [s32(c[b]), s32(c[b + 1]), s32(c[b + 2])]

    def mac(self, i, v):
        if v >= 1 << 43:
            self.flag |= 1 << (31 - i)
        elif v < -(1 << 43):
            self.flag |= 1 << (28 - i)
        return v

    def set_mac(self, i, v, sf):
        v = self.mac(i, v)
        r = v >> (12 if sf else 0)
        self.d[24 + i] = r & 0xFFFFFFFF
        return r

    def set_ir(self, i, v, lm):
        lo = 0 if lm else -0x8000
        if v > 0x7FFF:
            v = 0x7FFF
            self.flag |= 1 << (25 - i)
        elif v < lo:
            v = lo
            self.flag |= 1 << (25 - i)
        self.d[8 + i] = v & 0xFFFFFFFF

    def set_mac0(self, v):
        if v > 0x7FFFFFFF:
            self.flag |= 1 << 16
        elif v < -0x80000000:
            self.flag |= 1 << 15
        self.d[24] = v & 0xFFFFFFFF

    def push_sz(self, v):
        if v > 0xFFFF:
            v = 0xFFFF
            self.flag |= 1 << 18
        elif v < 0:
            v = 0
            self.flag |= 1 << 18
        d = self.d
        d[16], d[17], d[18], d[19] = d[17], d[18], d[19], v

    def push_sxy(self, x, y):
        def cl(v, bit):
            if v > 0x3FF:
                self.flag |= 1 << bit
                return 0x3FF
            if v < -0x400:
                self.flag |= 1 << bit
                return -0x400
            return v
        x = cl(x, 14)
        y = cl(y, 13)
        d = self.d
        d[12], d[13] = d[13], d[14]
        d[14] = (x & 0xFFFF) | ((y & 0xFFFF) << 16)

    def push_rgb(self, r, g, b):
        def cl(v, bit):
            if v < 0:
                self.flag |= 1 << bit
                return 0
            if v > 0xFF:
                self.flag |= 1 << bit
                return 0xFF
            return v
        code = (self.d[6] >> 24) & 0xFF
        d = self.d
        d[20], d[21] = d[21], d[22]
        d[22] = cl(r >> 4, 21) | (cl(g >> 4, 20) << 8) | (cl(b >> 4, 19) << 16) | (code << 24)

    def div(self):
        h = self.c[26] & 0xFFFF
        sz3 = self.d[19] & 0xFFFF
        if h < sz3 * 2:
            z = 0
            while z < 16 and not (sz3 & (0x8000 >> z)):
                z += 1
            n = h << z
            dd = sz3 << z
            u = UNR_TABLE[(dd - 0x7FC0) >> 7] + 0x101
            dd = (0x2000080 - (dd * u)) >> 8
            dd = (0x0000080 + (dd * u)) >> 8
            r = min(0x1FFFF, ((n * dd) + 0x8000) >> 16)
            return r
        self.flag |= 1 << 17
        return 0x1FFFF

    # --- commands ---
    # --- команди ---
    def rtp(self, v, sf, last):
        R, T = self.mat(0), self.tr(0)
        V = self.V(v)
        m = [self.set_mac(i + 1, (T[i] << 12) + R[i][0] * V[0] + R[i][1] * V[1] + R[i][2] * V[2], sf) for i in range(3)]
        lm = False
        self.set_ir(1, m[0], lm)
        self.set_ir(2, m[1], lm)
        # IR3: the saturation flag is computed from the value before the shift (a hardware quirk)
        # IR3: прапорець насичення обчислюємо за значенням до зсуву (особливість апаратури)
        z = m[2]
        v3 = max(-0x8000, min(0x7FFF, z))
        if (((T[2] << 12) + R[2][0] * V[0] + R[2][1] * V[1] + R[2][2] * V[2]) >> 12) != max(-0x8000, min(0x7FFF, ((T[2] << 12) + R[2][0] * V[0] + R[2][1] * V[1] + R[2][2] * V[2]) >> 12)):
            self.flag |= 1 << 22
        self.d[11] = v3 & 0xFFFFFFFF
        self.push_sz(((T[2] << 12) + R[2][0] * V[0] + R[2][1] * V[1] + R[2][2] * V[2]) >> 12)
        q = self.div()
        ofx, ofy = s32(self.c[24]), s32(self.c[25])
        x = (q * s16(self.d[9]) + ofx) >> 16
        y = (q * s16(self.d[10]) + ofy) >> 16
        self.push_sxy(x, y)
        if last:
            dqa, dqb = s16(self.c[27]), s32(self.c[28])
            m0 = q * dqa + dqb
            self.set_mac0(m0)
            ir0 = m0 >> 12
            if ir0 < 0:
                ir0 = 0
                self.flag |= 1 << 12
            elif ir0 > 0x1000:
                ir0 = 0x1000
                self.flag |= 1 << 12
            self.d[8] = ir0

    def command(self, op):
        self.flag = 0
        sf = (op >> 19) & 1
        lm = (op >> 10) & 1
        f = op & 0x3F
        d = self.d
        if f == 0x01:  # RTPS
            self.rtp(0, sf, True)
        elif f == 0x30:  # RTPT
            for v in range(3):
                self.rtp(v, sf, v == 2)
        elif f == 0x06:  # NCLIP
            x0, y0 = s16(d[12]), s16(d[12] >> 16)
            x1, y1 = s16(d[13]), s16(d[13] >> 16)
            x2, y2 = s16(d[14]), s16(d[14] >> 16)
            self.set_mac0(x0 * y1 + x1 * y2 + x2 * y0 - x0 * y2 - x1 * y0 - x2 * y1)
        elif f == 0x0C:  # OP
            R = self.mat(0)
            ir = [s16(d[9]), s16(d[10]), s16(d[11])]
            dd = [R[0][0], R[1][1], R[2][2]]
            m = [ir[2] * dd[1] - ir[1] * dd[2], ir[0] * dd[2] - ir[2] * dd[0], ir[1] * dd[0] - ir[0] * dd[1]]
            for i in range(3):
                self.set_ir(i + 1, self.set_mac(i + 1, m[i], sf), lm)
        elif f == 0x28:  # SQR
            ir = [s16(d[9]), s16(d[10]), s16(d[11])]
            for i in range(3):
                self.set_ir(i + 1, self.set_mac(i + 1, ir[i] * ir[i], sf), lm)
        elif f == 0x12:  # MVMVA
            mx = (op >> 17) & 3
            vx = (op >> 15) & 3
            cv = (op >> 13) & 3
            M = self.mat(mx)
            V = self.V(vx)
            T = self.tr(cv) if cv != 2 else [s32(self.c[21]), s32(self.c[22]), s32(self.c[23])]
            if cv == 2: # FC — the buggy mode: the result comes only from the second part / FC — помилковий режим: результат лише від другої частини
                for i in range(3):
                    self.set_ir(i + 1, self.set_mac(i + 1, (T[i] << 12) + M[i][0] * V[0], sf), False)
                for i in range(3):
                    self.set_ir(i + 1, self.set_mac(i + 1, M[i][1] * V[1] + M[i][2] * V[2], sf), lm)
            else:
                for i in range(3):
                    self.set_ir(i + 1, self.set_mac(i + 1, (T[i] << 12) + M[i][0] * V[0] + M[i][1] * V[1] + M[i][2] * V[2], sf), lm)
        elif f in (0x2D, 0x2E):  # AVSZ3 / AVSZ4
            zsf = s16(self.c[29] if f == 0x2D else self.c[30])
            sz = [d[16] & 0xFFFF, d[17] & 0xFFFF, d[18] & 0xFFFF, d[19] & 0xFFFF]
            s = (sz[1] + sz[2] + sz[3]) if f == 0x2D else sum(sz)
            m0 = zsf * s
            self.set_mac0(m0)
            otz = m0 >> 12
            if otz < 0:
                otz = 0
                self.flag |= 1 << 18
            elif otz > 0xFFFF:
                otz = 0xFFFF
                self.flag |= 1 << 18
            d[7] = otz
        elif f in (0x3D, 0x3E):  # GPF / GPL
            ir0 = s16(d[8])
            ir = [s16(d[9]), s16(d[10]), s16(d[11])]
            for i in range(3):
                base = (s32(d[25 + i]) << (12 if sf else 0)) if f == 0x3E else 0
                self.set_ir(i + 1, self.set_mac(i + 1, base + ir[i] * ir0, sf), lm)
            self.push_rgb(s32(d[25]), s32(d[26]), s32(d[27]))
        elif f == 0x2A:  # DPCT
            for _ in range(3):
                self._dpc(d[20], sf, lm)
        elif f in (0x10, 0x11, 0x29):  # DPCS / INTPL / DCPL
            self._dpc(d[6], sf, lm, intpl=(f == 0x11))
        else:
            raise NotImplementedError(f'GTE command 0x{f:02X}')

    def _dpc(self, rgb, sf, lm, intpl=False):
        d = self.d
        if intpl:
            src = [s16(d[9]) << 12, s16(d[10]) << 12, s16(d[11]) << 12]
        else:
            src = [(rgb & 0xFF) << 16, ((rgb >> 8) & 0xFF) << 16, ((rgb >> 16) & 0xFF) << 16]
        fc = [s32(self.c[21]) << 12, s32(self.c[22]) << 12, s32(self.c[23]) << 12]
        ir0 = s16(d[8])
        tmp = []
        for i in range(3):
            self.set_ir(i + 1, self.set_mac(i + 1, fc[i] - src[i], sf), False)
            tmp.append(s16(d[9 + i]))
        for i in range(3):
            self.set_ir(i + 1, self.set_mac(i + 1, src[i] + tmp[i] * ir0, sf), lm)
        self.push_rgb(s32(d[25]), s32(d[26]), s32(d[27]))


def install(mu, gte, last_pc):
    """Exception handler: executes the COP2 instruction at last_pc[0] and continues from the next one.

    Обробник винятків: виконує COP2-інструкцію за адресою last_pc[0] і продовжує з наступної."""
    def on_intr(uc, intno, data):
        try:
            _intr(uc)
        # Unicorn silently swallows an exception raised inside a hook, so we save it and stop the emulation
        # Unicorn мовчки поглинає виняток, що виник в обробнику, тож зберігаємо його й зупиняємо емуляцію
        except Exception as e:
            gte.error = f"{type(e).__name__}: {e}; intno={intno}"
            uc.emu_stop()

    def is_special(ins):
        op = ins >> 26
        return op in (0x10, 0x12, 0x32, 0x3A) or ins & 0xFC00003F == 0x0000000C

    def branch(uc, pc, ins):
        """Branch target, or None (not a branch); False means the branch is not taken.

        Ціль переходу або None (не перехід); False — перехід не виконується."""
        op = ins >> 26
        rs = uc.reg_read(REGN[(ins >> 21) & 31]) if (ins >> 21) & 31 else 0
        rtv = uc.reg_read(REGN[(ins >> 16) & 31]) if (ins >> 16) & 31 else 0
        tgt = (pc + 4 + (s16(ins) << 2)) & 0xFFFFFFFF
        if op in (2, 3):
            return ((pc + 4) & 0xF0000000) | ((ins & 0x3FFFFFF) << 2)
        if op == 0 and (ins & 0x3F) in (8, 9):
            return rs
        if op == 4:
            return tgt if rs == rtv else False
        if op == 5:
            return tgt if rs != rtv else False
        if op == 6:
            return tgt if s32(rs) <= 0 else False
        if op == 7:
            return tgt if s32(rs) > 0 else False
        if op == 1:
            ge = (ins >> 16) & 1
            return tgt if ((s32(rs) >= 0) if ge else (s32(rs) < 0)) else False
        return None

    def _intr(uc):
        pc = last_pc[0]
        ins0 = int.from_bytes(uc.mem_read(pc & 0x1FFFFFFF, 4), 'little')
        nxt = None
        if is_special(ins0):
            fpc, ins = pc, ins0
        else:
            br = branch(uc, pc, ins0)
            ds = int.from_bytes(uc.mem_read((pc + 4) & 0x1FFFFFFF, 4), 'little')
            if br is not None and is_special(ds):
                # an exception in the delay slot: we execute it, then the branch target or pc + 8
                # виняток у слоті затримки: виконуємо його, далі — ціль переходу або pc + 8
                fpc, ins = pc + 4, ds
                nxt = br if br is not False else pc + 8
                if (ins0 >> 26) == 3 or (ins0 >> 26 == 0 and (ins0 & 0x3F) == 9):
                    uc.reg_write(REGN[31 if ins0 >> 26 == 3 else (ins0 >> 11) & 31], (pc + 8) & 0xFFFFFFFF)
            elif br not in (None, False):
                t = int.from_bytes(uc.mem_read(br & 0x1FFFFFFF, 4), 'little')
                if not is_special(t):
                    raise NotImplementedError(f'exception after {ins0:08X} at {pc:08X}')
                fpc, ins = br, t
            else:
                raise NotImplementedError(f'exception at instruction {ins0:08X}')
        exec_special(uc, ins)
        if nxt is None:
            nxt = fpc + 4
        uc.reg_write(UC_MIPS_REG_PC, nxt & 0xFFFFFFFF)

    def exec_special(uc, ins):
        op = ins >> 26
        rt = (ins >> 16) & 31
        rd = (ins >> 11) & 31
        if op == 0x12:
            sub = (ins >> 21) & 31
            if ins & (1 << 25):
                gte.command(ins)
            elif sub == 0:  # mfc2
                if rt:
                    uc.reg_write(REGN[rt], gte.read_data(rd))
            elif sub == 2:  # cfc2
                if rt:
                    uc.reg_write(REGN[rt], gte.read_ctrl(rd))
            elif sub == 4:  # mtc2
                gte.write_data(rd, uc.reg_read(REGN[rt]))
            elif sub == 6:  # ctc2
                gte.write_ctrl(rd, uc.reg_read(REGN[rt]))
            else:
                raise NotImplementedError(f'COP2 {ins:08X}')
        elif op in (0x32, 0x3A):  # lwc2 / swc2
            base = (ins >> 21) & 31
            addr = (uc.reg_read(REGN[base]) + s16(ins)) & 0x1FFFFFFF
            if op == 0x32:
                gte.write_data(rt, int.from_bytes(uc.mem_read(addr, 4), 'little'))
            else:
                uc.mem_write(addr, gte.read_data(rt).to_bytes(4, 'little'))
        elif op == 0x10: # cop0 — skip it, mfc0 gives 0 / cop0 — пропускаємо, mfc0 дає 0
            if ((ins >> 21) & 31) == 0 and rt:
                uc.reg_write(REGN[rt], 0)
        # syscall — PsyQ critical sections: skip them
        # syscall — критичні секції PsyQ: пропускаємо

    from unicorn import UC_HOOK_INTR
    mu.hook_add(UC_HOOK_INTR, on_intr)
