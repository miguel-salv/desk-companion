#ifndef ARDUINO_H
#define ARDUINO_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>
#include <math.h>

#ifdef __cplusplus
#include <cstdarg>
#endif

#ifdef __cplusplus
extern "C" {
#endif

uint32_t millis(void);
void delay(uint32_t ms);

#ifdef __cplusplus
}

bool getLocalTime(struct tm *info, uint32_t timeout_ms = 5000);
void configTime(long gmt_offset_sec, int daylight_offset_sec,
                const char *server1, const char *server2 = nullptr);

class SimSerial {
public:
    void begin(unsigned long) {}
    void print(const char *s) { if (s) fputs(s, stdout); fflush(stdout); }
    void println(const char *s) { if (s) puts(s); else putchar('\n'); fflush(stdout); }
    void println() { putchar('\n'); fflush(stdout); }
    void printf(const char *fmt, ...) {
        va_list ap;
        va_start(ap, fmt);
        vprintf(fmt, ap);
        va_end(ap);
        fflush(stdout);
    }
};

extern SimSerial Serial;
#endif

#ifndef PI
#define PI 3.14159265358979323846
#endif

#endif
