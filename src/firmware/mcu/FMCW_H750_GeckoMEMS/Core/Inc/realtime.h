#ifndef H750_REALTIME_H
#define H750_REALTIME_H

/* CubeIDE's default Debug configuration is -O0. The 10 us playback deadline
   still requires optimized code; keep only the IRQ/SPI path at -O2. */
#if defined(__GNUC__) && !defined(FMCW_HOST_TEST)
#define H750_REALTIME __attribute__((optimize("O2")))
#else
#define H750_REALTIME
#endif

#endif
