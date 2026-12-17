// Switch port, loader (rrj.nro). hbloader maps an NRO at a random address, usually above 4 GB, but the game keeps
// 32-bit pointers (P32) to its own code and data. So rrj.nro carries the game's NRO inside it and maps that below
// 4 GB itself, the way hbloader maps NROs: a copy in the heap is aliased to the chosen address with
// svcMapProcessCodeMemory and its segments get their permissions. The game gets hbloader's config with the heap
// shortened by the copy, returns here when it exits, and is unmapped before hbloader regains control.
// Порт на Switch, завантажувач (rrj.nro). hbloader розміщує NRO за випадковою адресою, зазвичай вище 4 ГБ, а гра
// тримає 32-бітні покажчики (P32) на свій код і дані. Тож rrj.nro несе в собі NRO гри й сам розміщує його нижче
// 4 ГБ так само, як hbloader розміщує NRO: копію в купі відображаємо на обрану адресу через
// svcMapProcessCodeMemory, а її сегментам ставимо права доступу. Гра отримує конфігурацію hbloader з купою,
// вкороченою на цю копію, повертається сюди після виходу, і її відображення знімаємо до того, як керування
// повернеться до hbloader.
#include <switch.h>
#include <string.h>

extern const u8 rrj_game[], rrj_game_end[];
int Loader_CallGame(void* config, u64 mainThread, u64 entry);

u64 g_gameAddr; // the game's entry point while it is mapped (exceptions go there) / точка входу гри, поки її відображено (туди йдуть винятки)
static ConfigEntry* sConfig;
static ConfigEntry sGameConfig[64];

// The services stay closed: the loader needs none, and the game opens its own
// Служби лишаються закритими: завантажувачу вони не потрібні, а гра відкриває свої
void __appInit(void) {}
void __appExit(void) {}

// Keeps hbloader's config: the game gets a copy of it / Зберігає конфігурацію hbloader: гра отримує її копію
void __real___libnx_init(void* ctx, Handle mainThread, void* savedLr);
void __wrap___libnx_init(void* ctx, Handle mainThread, void* savedLr) {
    sConfig = ctx;
    __real___libnx_init(ctx, mainThread, savedLr);
}

// Addresses tried for the game, all below 4 GB and clear of the PS1 windows the game maps (0x1F800000 scratchpad,
// 0x80000000 RAM and the primitive buffer up to 0x80800000)
// Адреси, які пробуємо для гри: усі нижче 4 ГБ і поза вікнами PS1, які відображає гра (scratchpad 0x1F800000,
// RAM 0x80000000 і буфер примітивів до 0x80800000)
static const u64 kBases[] = {0x60000000, 0x40000000, 0x90000000, 0xC0000000, 0x20000000};

static int Overlaps(u64 a, u64 n, u64 b, u64 m) {
    return a < b + m && b < a + n;
}

static int IsFree(u64 addr, u64 size) {
    MemoryInfo mi;
    u32 pi;
    if (R_FAILED(svcQueryMemory(&mi, &pi, addr))) return 0;
    return mi.type == MemType_Unmapped && mi.addr + mi.size >= addr + size;
}

int main(int argc, char** argv) {
    const NroHeader* h = (const NroHeader*)(rrj_game + sizeof(NroStart));
    Handle proc = envGetOwnProcessHandle();
    u64 heapAddr = (u64)envGetHeapOverrideAddr(), heapSize = envGetHeapOverrideSize();
    u64 fileSize, total, rwSize, src, dst = 0;
    u8 tls[0x100];
    int i, n, rc;

    if (h->magic != 0x304F524E || sConfig == NULL || proc == INVALID_HANDLE || !envHasHeapOverride()) {
        return MAKERESULT(Module_HomebrewLoader, 100); // not started by hbloader on Atmosphère / не запущено через hbloader на Atmosphère
    }
    fileSize = h->size;
    total = (fileSize + h->bss_size + 0xFFF) & ~0xFFFull;
    rwSize = (h->segments[2].size + h->bss_size + 0xFFF) & ~0xFFFull;
    if (fileSize > (u64)(rrj_game_end - rrj_game) || total + 0x1000000 > heapSize) {
        return MAKERESULT(Module_HomebrewLoader, 101); // the heap is too small / купа замала
    }
    // the copy goes to the top of the heap; the game's heap ends below it
    // копія йде на верх купи; купа гри закінчується нижче неї
    src = (heapAddr + heapSize - total) & ~0xFFFull;
    memcpy((void*)src, rrj_game, fileSize);
    memset((void*)(src + fileSize), 0, total - fileSize);
    armDCacheFlush((void*)src, total);

    for (i = 0; i < (int)(sizeof(kBases) / sizeof(kBases[0])); i++) {
        u64 b = kBases[i];
        if (b + total > 0x100000000ull || Overlaps(b, total, 0x1F800000, 0x3000) ||
            Overlaps(b, total, 0x80000000, 0x800000) || !IsFree(b, total)) {
            continue;
        }
        if (R_SUCCEEDED(svcMapProcessCodeMemory(proc, b, src, total))) {
            dst = b;
            break;
        }
    }
    if (dst == 0) {
        return MAKERESULT(Module_HomebrewLoader, 102); // no free address below 4 GB / немає вільної адреси нижче 4 ГБ
    }
    svcSetProcessMemoryPermission(proc, dst + h->segments[0].file_off, h->segments[0].size, Perm_Rx);
    svcSetProcessMemoryPermission(proc, dst + h->segments[1].file_off, h->segments[1].size, Perm_R);
    svcSetProcessMemoryPermission(proc, dst + h->segments[2].file_off, rwSize, Perm_Rw);
    // debuggers and crash reports learn about the new module, as from hbloader
    // налагоджувачі й звіти про збої дізнаються про новий модуль, як від hbloader
    svcBreak(BreakReason_NotificationOnlyFlag | BreakReason_PostLoadDll, dst, total);

    for (n = 0; n < 63 && sConfig[n].Key != EntryType_EndOfList; n++) {
        sGameConfig[n] = sConfig[n];
        if (sGameConfig[n].Key == EntryType_OverrideHeap) {
            sGameConfig[n].Value[1] = src - heapAddr;
        }
    }
    sGameConfig[n] = sConfig[n]; // EndOfList (it may carry a notice text) / EndOfList (може нести текст повідомлення)
    sGameConfig[n].Key = EntryType_EndOfList; // also when the list was longer than ours / і тоді, коли список довший за наш

    // the game's libnx init rewrites the thread's TLS block; the loader's own exit needs it back
    // ініціалізація libnx у грі переписує блок TLS потоку; власному виходу завантажувача він потрібен назад
    memcpy(tls, (u8*)armGetTls() + 0x100, sizeof(tls));
    g_gameAddr = dst;
    rc = Loader_CallGame(sGameConfig, UINT64_MAX, dst);
    g_gameAddr = 0;
    memcpy((u8*)armGetTls() + 0x100, tls, sizeof(tls));

    svcBreak(BreakReason_NotificationOnlyFlag | BreakReason_PreUnloadDll, dst, total);
    svcUnmapProcessCodeMemory(proc, dst + h->segments[0].file_off, src + h->segments[0].file_off, h->segments[0].size);
    svcUnmapProcessCodeMemory(proc, dst + h->segments[1].file_off, src + h->segments[1].file_off, h->segments[1].size);
    svcUnmapProcessCodeMemory(proc, dst + h->segments[2].file_off, src + h->segments[2].file_off, rwSize);
    svcBreak(BreakReason_NotificationOnlyFlag | BreakReason_PostUnloadDll, dst, total);
    (void)argc;
    (void)argv;
    return rc;
}
