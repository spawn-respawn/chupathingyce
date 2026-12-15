/* Boundary shared by the host ABI and the port's 32-bit game types. */
#ifndef CHUPA_LIBRARY_H
#define CHUPA_LIBRARY_H
struct chupa_level {
    char build[32];
    unsigned int type, checksum, extent, tags_start, tags_size;
};
int chupa_level_info(const char *name, struct chupa_level *level);
int chupa_level_open(const char *name, struct chupa_level *level);
int chupa_level_read(int offset, int size, void *data);
void chupa_level_close(void);
#endif
