#ifndef _WIN32
#define _DEFAULT_SOURCE
#endif
#include "serial.h"
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>

static HANDLE port;

static int open_port(const char *name, DWORD access)
{
    char path[256];
    if (snprintf(path, sizeof(path), "\\\\.\\%s", name) >= (int)sizeof(path)) {
        SetLastError(ERROR_INVALID_NAME);
        return -1;
    }
    port = CreateFileA(path, access, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (port == INVALID_HANDLE_VALUE)
        return -1;

    DCB settings = {0};
    settings.DCBlength = sizeof(settings);
    COMMTIMEOUTS timeouts = {0};
    if (!GetCommState(port, &settings))
        goto failed;
    settings.BaudRate = CBR_115200;
    settings.ByteSize = 8;
    settings.Parity = NOPARITY;
    settings.StopBits = ONESTOPBIT;
    settings.fBinary = TRUE;
    settings.fParity = settings.fOutX = settings.fInX = FALSE;
    settings.fOutxCtsFlow = settings.fOutxDsrFlow = FALSE;
    settings.fDtrControl = DTR_CONTROL_DISABLE;
    settings.fRtsControl = RTS_CONTROL_DISABLE;
    settings.fDsrSensitivity = settings.fAbortOnError = FALSE;
    settings.fNull = settings.fErrorChar = FALSE;
    timeouts.ReadIntervalTimeout = MAXDWORD;
    timeouts.ReadTotalTimeoutMultiplier = MAXDWORD;
    timeouts.ReadTotalTimeoutConstant = 1000;
    timeouts.WriteTotalTimeoutConstant = 1000;
    if (SetCommState(port, &settings) && SetCommTimeouts(port, &timeouts))
        return 0;
failed:
    {
        DWORD error = GetLastError();
        CloseHandle(port);
        SetLastError(error);
    }
    return -1;
}

int serial_open_reader(const char *name) { return open_port(name, GENERIC_READ); }
int serial_open_writer(const char *name) { return open_port(name, GENERIC_WRITE); }
void serial_close(void) { CloseHandle(port); }
void serial_error(const char *operation)
{
    fprintf(stderr, "%s: Windows error %lu\n", operation, (unsigned long)GetLastError());
}

int serial_read(char *buffer, int size)
{
    DWORD count;
    return ReadFile(port, buffer, (DWORD)size, &count, NULL) ? (int)count : -1;
}

static int write_bytes(const char *data, int size)
{
    DWORD count;
    return WriteFile(port, data, (DWORD)size, &count, NULL) ? (int)count : -1;
}
#else
#include <errno.h>
#include <fcntl.h>
#include <termios.h>
#include <unistd.h>

static int port;

static int open_port(const char *name, int mode)
{
    struct termios settings;
    port = open(name, mode | O_NOCTTY);
    if (port == -1)
        return -1;
    if (tcgetattr(port, &settings) == 0) {
        cfmakeraw(&settings);
        settings.c_cflag |= CLOCAL | CREAD;
        settings.c_cflag &= ~(CSTOPB | CRTSCTS);
        settings.c_cc[VMIN] = 0;
        settings.c_cc[VTIME] = 10;
        if (cfsetispeed(&settings, B115200) == 0 &&
            cfsetospeed(&settings, B115200) == 0 &&
            tcsetattr(port, TCSANOW, &settings) == 0)
            return 0;
    }
    int error = errno;
    close(port);
    errno = error;
    return -1;
}

int serial_open_reader(const char *name) { return open_port(name, O_RDONLY); }
int serial_open_writer(const char *name) { return open_port(name, O_WRONLY); }
void serial_close(void) { close(port); }
void serial_error(const char *operation) { perror(operation); }
int serial_read(char *buffer, int size) { return (int)read(port, buffer, size); }
static int write_bytes(const char *data, int size) { return (int)write(port, data, size); }
#endif

int serial_write_line(const char *line)
{
    int left = (int)strlen(line);
    while (left > 0) {
        int written = write_bytes(line, left);
        if (written <= 0)
            return -1;
        line += written;
        left -= written;
    }
#ifdef _WIN32
    return 0;
#else
    return tcdrain(port);
#endif
}
