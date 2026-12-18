// PC port: wrappers that the linker puts around the game's GPU and MDEC calls (-Wl,--wrap=...). PutDispEnv marks
// the end of a frame and is always wrapped; the other wrappers only write to the log (RRJ_GPULOG, RRJ_MDECLOG)
// and are linked only into a build with -DRRJ_DEBUG_WRAPS=ON (port/CMakeLists.txt).
// ПК-порт: обгортки, які лінкер ставить навколо викликів GPU і MDEC із гри (-Wl,--wrap=...). PutDispEnv позначає
// кінець кадру, тож її обгорнуто завжди; решта обгорток лише пише в журнал (RRJ_GPULOG, RRJ_MDECLOG) і
// потрапляє тільки у збірку з -DRRJ_DEBUG_WRAPS=ON (port/CMakeLists.txt).
#include <stdio.h>
#include <stdlib.h>
#include "port.h"

// ---------------------------------------------------------------- end of frame / кінець кадру

void* __real_PutDispEnv(void* env);

// On the PS1 a frame ends when the game switches the display to the other buffer; at that moment PsyCross must
// swap the window buffers. (PsyCross does this by itself only in ResetGraph and in 24-bit mode; REDRIVER2 calls
// PsyX_EndScene from its own code.) The frame must be drawn with the DISPENV it was built for, so the draw
// batches queued so far (PsyCross "splits") are flushed before the new DISPENV is set.
// На PS1 кадр закінчується, коли гра перемикає показ на інший буфер; у цей момент PsyCross має обміняти буфери
// вікна. (Сам PsyCross робить це лише в ResetGraph і у 24-бітному режимі; REDRIVER2 викликає PsyX_EndScene із
// власного коду.) Кадр треба намалювати з тим DISPENV, для якого його будували, тож накопичені пакети
// малювання (у PsyCross — «splits») виводимо ще до встановлення нового DISPENV.
void* __wrap_PutDispEnv(void* env) {
    double t0 = PortClock_Seconds();
    void* r;

#ifdef RRJ_DEBUG_WRAPS
    {
        extern int Port_GpuLog(void);
        short* e = (short*)env;
        if (Port_GpuLog()) {
            fprintf(stderr, "[%.3f] GPU: PutDispEnv %d,%d %dx%d screen %d,%d %dx%d rgb24 %d\n", t0, e[0], e[1], e[2],
                    e[3], e[4], e[5], e[6], e[7], ((unsigned char*)env)[DISPENV_ISRGB24]);
        }
    }
#endif
    FlushSplits();
    r = __real_PutDispEnv(env);
    if (!((unsigned char*)env)[DISPENV_ISRGB24]) {
        PsyX_EndScene();
    }
    Port_FrameShown(PortClock_Seconds() - t0);
    Port_MenuCheck(); // the settings menu opens between two frames / меню налаштувань відкривається між двома кадрами
    return r;
}

// Called for every shown frame. Once a second it flushes the log; with RRJ_FPS set it also logs the number of
// frames shown in that second, the average time to present a frame (scene drawing + EndScene) and the time the
// game spent waiting
// Викликають для кожного показаного кадру. Раз на секунду скидає журнал на диск; якщо задано RRJ_FPS, ще й пише
// в журнал кількість кадрів, показаних за цю секунду, середній час показу кадру (малювання сцени + EndScene) і
// час, який гра провела в очікуванні
extern int g_portVramUploads, g_portFbReads;
// low-memory accesses the platform's exception handler redirected (each one a trip through the kernel); RRJ_FPS
// shows how many per second
// звертання до низької пам'яті, які перенаправив обробник винятків платформи (кожне — шлях через ядро); RRJ_FPS
// показує, скільки їх за секунду
volatile unsigned int gPortLowHits;
extern double g_portVramUploadSec, g_portFbReadSec, g_portMdecSec;
extern double g_portGpuSec, g_portGpuMaxSec, g_portGpuWaitSec;
extern int g_windowWidth, g_windowHeight;
void Port_FrameShown(double presentSeconds) {
    static int on = -1, n;
    static double next, spent, last, minDt = 1e9, maxDt;
    static unsigned int sLowLast, sTickLast;
    double now = PortClock_Seconds();

    if (on < 0) on = getenv("RRJ_FPS") != NULL;
    n++;
    spent += presentSeconds;
    if (last > 0) { // frame pacing: the shortest and longest interval between shown frames / рівномірність: найкоротший і найдовший інтервал між показаними кадрами
        double dt = now - last;
        if (dt < minDt) minDt = dt;
        if (dt > maxDt) maxDt = dt;
    }
    last = now;
    if (now < next) return;
    if (on) {
        fprintf(stderr, "[%.0f] FPS %d show %.1f ms idle %.0f spin %.0f ms/s frame %.1f..%.1f ms vram %d/%.0f ms fbread %d/%.0f ms low %u mdec %.0f ms tick %u scene %dx%d gpu %.1f max %.1f ms wait %.0f ms/s\n", now, n,
                spent * 1000 / n, gPortIdleTime * 1000, gPortSpinTime * 1000, minDt * 1000, maxDt * 1000,
                g_portVramUploads, g_portVramUploadSec * 1000, g_portFbReads, g_portFbReadSec * 1000,
                gPortLowHits - sLowLast, g_portMdecSec * 1000, gPortTimerTicks - sTickLast,
                g_windowWidth, g_windowHeight, g_portGpuSec * 1000 / n, g_portGpuMaxSec * 1000, g_portGpuWaitSec * 1000);
    }
    minDt = 1e9;
    maxDt = 0;
    // not fflush(NULL): that also locks the disc image, which the CD thread may be reading from the SD card
    // не fflush(NULL): так блокується й образ диска, з якого потік CD саме може читати з SD-картки
    fflush(stdout);
    fflush(stderr);
    n = 0;
    spent = 0;
    gPortIdleTime = 0;
    gPortSpinTime = 0;
    sLowLast = gPortLowHits;
    sTickLast = gPortTimerTicks;
    g_portVramUploads = g_portFbReads = 0;
    g_portVramUploadSec = g_portFbReadSec = g_portMdecSec = 0;
    g_portGpuSec = g_portGpuMaxSec = g_portGpuWaitSec = 0;
    next = now + 1.0;
}

#ifdef RRJ_DEBUG_WRAPS
// ---------------------------------------------------------------- logging wrappers / обгортки, що пишуть у журнал

// RRJ_GPULOG=1 logs all the time; RRJ_GPULOG=t logs only for 0.1 s starting at second t (enough to see the
// sequence of operations of one frame)
// RRJ_GPULOG=1 — журнал пишемо весь час; RRJ_GPULOG=t — лише 0,1 с, починаючи із секунди t (цього досить, щоб
// побачити послідовність операцій одного кадру)
int Port_GpuLog(void) {
    static double at = -2;
    const char* e;
    double t;
    if (at == -2) {
        e = getenv("RRJ_GPULOG");
        at = e == NULL ? -1 : atof(e) > 1 ? atof(e) : 0;
    }
    if (at < 0) return 0;
    if (at == 0) return 1;
    t = PortClock_Seconds();
    return t >= at && t < at + 0.1;
}

void __real_DrawOTag(unsigned int* p);
void __wrap_DrawOTag(unsigned int* p) {
    if (Port_GpuLog()) fprintf(stderr, "[%.3f] GPU: DrawOTag %p\n", PortClock_Seconds(), (void*)p);
    __real_DrawOTag(p);
}

int __real_LoadImage(PortRect* r, unsigned int* p);
int __wrap_LoadImage(PortRect* r, unsigned int* p) {
    static int n;
    if (Port_GpuLog() && n++ < 3000) fprintf(stderr, "GPU: LoadImage %d,%d %dx%d\n", r->x, r->y, r->w, r->h);
    return __real_LoadImage(r, p);
}

int __real_ClearImage(PortRect* r, int cr, int cg, int cb);
int __wrap_ClearImage(PortRect* r, int cr, int cg, int cb) {
    if (Port_GpuLog()) fprintf(stderr, "GPU: ClearImage %d,%d %dx%d\n", r->x, r->y, r->w, r->h);
    return __real_ClearImage(r, cr, cg, cb);
}

void* __real_PutDrawEnv(void* env);
void* __wrap_PutDrawEnv(void* env) {
    short* e = (short*)env;
    if (Port_GpuLog()) {
        fprintf(stderr, "GPU: PutDrawEnv clip %d,%d %dx%d ofs %d,%d isbg %d\n", e[0], e[1], e[2], e[3], e[4], e[5],
                ((unsigned char*)env)[DRAWENV_ISBG]);
    }
    return __real_PutDrawEnv(env);
}

// RRJ_MDECLOG: the game's libpress calls / RRJ_MDECLOG: виклики libpress гри
static int MdecLog(void) {
    static int on = -1;
    if (on < 0) on = getenv("RRJ_MDECLOG") != NULL;
    return on;
}

void __real_DecDCTin(unsigned int* buf, int mode);
void __wrap_DecDCTin(unsigned int* buf, int mode) {
    if (MdecLog()) fprintf(stderr, "[%.2f] MDEC: in %p mode %d\n", PortClock_Seconds(), (void*)buf, mode);
    __real_DecDCTin(buf, mode);
}

void __real_DecDCTout(unsigned int* buf, int size);
void __wrap_DecDCTout(unsigned int* buf, int size) {
    if (MdecLog()) fprintf(stderr, "MDEC: out %p size %d\n", (void*)buf, size);
    __real_DecDCTout(buf, size);
}

int __real_DecDCToutCallback(void (*f)(void));
int __wrap_DecDCToutCallback(void (*f)(void)) {
    if (MdecLog()) fprintf(stderr, "MDEC: outCallback %p\n", (void*)f);
    return __real_DecDCToutCallback(f);
}
#endif
