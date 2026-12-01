#ifndef SERIAL_H
#define SERIAL_H

int serial_open_writer(const char *name);
int serial_open_reader(const char *name);
int serial_read(char *buffer, int size);
int serial_write_line(const char *line);
void serial_close(void);
void serial_error(const char *operation);

#endif
