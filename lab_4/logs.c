#include "logs.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { HOUR = 3600, DAY = 24 * HOUR, MONTH_DAYS = 30 };

typedef struct {
    time_t start;
    double sum;
    unsigned count;
} Average;

typedef struct {
    int first, count;
    Average hour, day;  
} Header;

typedef struct {
    time_t when;
    double value;
} Record;

typedef struct {
    const char *name;
    int capacity;
    FILE *file;
    Header header;
} Ring;


static Ring raw = {.name = "measurements.log", .capacity = 2 * DAY};
static Ring hourly = {.name = "hourly.log", .capacity = MONTH_DAYS * 24 + 1};
static Ring daily = {.name = "daily.log", .capacity = 366};

static void fail(const char *name)
{
    perror(name);
    exit(EXIT_FAILURE);
}

static void seek_to(Ring *r, long offset)
{
    if (fseek(r->file, offset, SEEK_SET) != 0)
        fail(r->name);
}

static void save_header(Ring *r)
{
    seek_to(r, 0);
    if (fwrite(&r->header, sizeof(Header), 1, r->file) != 1 || fflush(r->file))
        fail(r->name);
}

static void open_ring(Ring *r, int read_only)
{
    r->file = fopen(r->name, read_only ? "rb" : "r+b");
    if (!r->file && !read_only && errno == ENOENT) {
        r->file = fopen(r->name, "w+b");
        if (!r->file)
            fail(r->name);
        r->header = (Header){0};
        save_header(r);
        return;
    }
    if (!r->file)
        fail(r->name);
    if (fread(&r->header, sizeof(Header), 1, r->file) != 1 ||
        r->header.first < 0 || r->header.first >= r->capacity ||
        r->header.count < 0 || r->header.count > r->capacity) {
        fprintf(stderr, "%s: invalid log header\n", r->name);
        exit(EXIT_FAILURE);
    }
}

static void seek_record(Ring *r, int index)
{
    int slot = (r->header.first + index) % r->capacity;
    seek_to(r, (long)(sizeof(Header) + (size_t)slot * sizeof(Record)));
}

static Record read_record(Ring *r, int index)
{
    Record record;
    seek_record(r, index);
    if (fread(&record, sizeof(record), 1, r->file) != 1) {
        fprintf(stderr, "%s: cannot read record\n", r->name);
        exit(EXIT_FAILURE);
    }
    return record;
}

static void append(Ring *r, time_t when, double value)
{
    if (r->header.count == r->capacity) {
        fprintf(stderr, "%s: all slots still contain live records\n", r->name);
        exit(EXIT_FAILURE);
    }
    Record record = {when, value};
    seek_record(r, r->header.count);
    if (fwrite(&record, sizeof(record), 1, r->file) != 1)
        fail(r->name);
    r->header.count++;
    save_header(r);
}

static void expire_before(Ring *r, time_t cutoff)
{
    int previous = r->header.count;
    while (r->header.count && read_record(r, 0).when < cutoff) {
        r->header.first = (r->header.first + 1) % r->capacity;
        r->header.count--;
    }
    if (previous != r->header.count)
        save_header(r);
}

static int finish(Average *a, Ring *dest, time_t current, time_t cutoff)
{
    if (!a->count || a->start == current)
        return 0;
    if (a->start >= cutoff &&
        (!dest->header.count || read_record(dest, dest->header.count - 1).when < a->start))
        append(dest, a->start, a->sum / a->count);
    *a = (Average){0};
    return 1;
}

static time_t hour_start, day_start;
static time_t last_tick;
static int have_tick;

void logs_open(void)
{
    open_ring(&raw, 0);
    open_ring(&hourly, 0);
    open_ring(&daily, 0);
    have_tick = 0;
}

void logs_tick(time_t now)
{
    if (have_tick && now == last_tick)
        return;
    last_tick = now;
    have_tick = 1;
    struct tm date = *localtime(&now);
    hour_start = now - date.tm_min * 60 - date.tm_sec;
    date.tm_hour = date.tm_min = date.tm_sec = 0;
    date.tm_isdst = -1;
    day_start = mktime(&date);
    date.tm_mon = 0;
    date.tm_mday = 1;
    date.tm_isdst = -1;
    time_t year_start = mktime(&date);
    time_t month_cutoff = now - (time_t)MONTH_DAYS * DAY;

    expire_before(&raw, now - DAY + 1);
    expire_before(&hourly, month_cutoff);
    expire_before(&daily, year_start);
    int hour_done = finish(&raw.header.hour, &hourly, hour_start, month_cutoff);
    int day_done = finish(&raw.header.day, &daily, day_start, year_start);
    if (hour_done || day_done)
        save_header(&raw);
}

static void add_to(Average *a, time_t start, double temperature)
{
    a->start = start;
    a->sum += temperature;
    a->count++;
}

void logs_add(time_t now, double temperature)
{
    logs_tick(now);
    add_to(&raw.header.hour, hour_start, temperature);
    add_to(&raw.header.day, day_start, temperature);
    append(&raw, now, temperature);
}

void logs_close(void)
{
    fclose(raw.file);
    fclose(hourly.file);
    fclose(daily.file);
}

void print_temperature(time_t when, double value)
{
    char stamp[32];
    strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S", localtime(&when));
    printf("%s  %.2f\n", stamp, value);
}

void logs_show(const char *name)
{
    Ring *all[] = {&raw, &hourly, &daily};
    for (int i = 0; i < 3; i++) {
        Ring *r = all[i];
        if (strcmp(name, r->name) != 0)
            continue;
        open_ring(r, 1);
        for (int j = 0; j < r->header.count; j++) {
            Record record = read_record(r, j);
            print_temperature(record.when, record.value);
        }
        fclose(r->file);
        return;
    }
    fprintf(stderr, "Choose measurements.log, hourly.log or daily.log\n");
    exit(EXIT_FAILURE);
}
