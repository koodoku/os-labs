#include "serial.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "Usage: %s PORT\n", argv[0]);
        return 1;
    }
    if (serial_open_writer(argv[1]) < 0) {
        serial_error(argv[1]);
        return 1;
    }

    int tenths = 200;
    srand((unsigned)time(NULL));
    for (;;) {
        char line[32];
        snprintf(line, sizeof(line), "%.1f\n", tenths / 10.0);
        if (serial_write_line(line) < 0)
            break;
        tenths += rand() % 3 - 1;
#ifdef _WIN32
        Sleep(1000);
#else
        sleep(1);
#endif
    }
    serial_error("write");
    serial_close();
    return 1;
}
