#include "logs.h"
#include "serial.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void process_line(char *line)
{
    char *end;
    double value = strtod(line, &end);
    if (end == line || *end != '\0' || !isfinite(value))
        return;
    time_t now = time(NULL);
    logs_add(now, value);
    print_temperature(now, value);
    fflush(stdout);
}

int main(int argc, char **argv)
{
    if (argc == 3 && strcmp(argv[1], "--show") == 0) {
        logs_show(argv[2]);
        return 0;
    }
    if (argc != 2) {
        fprintf(stderr, "Usage: %s PORT or %s --show LOGFILE\n", argv[0], argv[0]);
        return 1;
    }
    if (serial_open_reader(argv[1]) < 0) {
        serial_error(argv[1]);
        return 1;
    }
    logs_open();
    char buffer[128], line[32];
    size_t length = 0;
    for (;;) {
        logs_tick(time(NULL));
        int count = serial_read(buffer, sizeof(buffer));
        if (count < 0)
            break;
        for (int i = 0; i < count; i++) {
            if (buffer[i] == '\n') {
                if (length && length < sizeof(line)) {
                    if (line[length - 1] == '\r')
                        length--;
                    line[length] = '\0';
                    process_line(line);
                }
                length = 0;
            } else if (length < sizeof(line)) {
                line[length++] = buffer[i];
            }
        }
    }
    serial_error("read");
    serial_close();
    logs_close();
    return 1;
}
