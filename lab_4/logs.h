#ifndef LOGS_H
#define LOGS_H

#include <time.h>

void logs_open(void);
void logs_tick(time_t now);
void logs_add(time_t now, double temperature);
void logs_close(void);
void logs_show(const char *name);
void print_temperature(time_t when, double value);

#endif
