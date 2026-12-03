/*+===================================================================
  File:      host_afp.h

  Summary:   Native AFP session interface.

  Classes:   None.

  Functions: Session lifecycle and AFP command declarations.

  Origin:    ROMAW native Apple Filing Protocol client.

  Copyright and Legal notices: See COPYING.
===================================================================+*/
#ifndef RSYS_HOST_AFP_H
#define RSYS_HOST_AFP_H
#include <stdint.h>

#define ROMAW_AFP_TRANSPORT_ERROR INT32_MIN

typedef struct romaw_afp_session romaw_afp_session;
romaw_afp_session* romaw_afp_connect(uint32_t address, uint16_t port, int32_t* error);
int32_t romaw_afp_command(romaw_afp_session* session, const void* request, unsigned size, void* reply,
                          unsigned capacity, unsigned* received);
int32_t romaw_afp_open_volume_attributes(romaw_afp_session* session, const char* name, uint16_t* volume,
                                         uint16_t* attributes);
int32_t romaw_afp_open_volume(romaw_afp_session* session, const char* name, uint16_t* volume);
int32_t romaw_afp_close_volume(romaw_afp_session* session, uint16_t volume);

typedef struct {
    unsigned count;

    struct {
        char name[256];
        uint8_t flags;
    } items[255];
} romaw_afp_volume_list;

int32_t romaw_afp_list_volumes(romaw_afp_session* session, romaw_afp_volume_list* volumes);

typedef struct {
    uint32_t node_id, parent_id;
    uint32_t created, modified, backup;
    uint32_t data_length, resource_length;
    uint16_t children;
    unsigned char finder_info[32];
    int directory;
    char name[256];
} romaw_afp_entry;

int32_t romaw_afp_enumerate(romaw_afp_session* session, uint16_t volume, uint32_t directory, uint32_t index,
                            romaw_afp_entry* entry);
int32_t romaw_afp_lookup(romaw_afp_session* session, uint16_t volume, uint32_t directory, const char* path,
                         unsigned length, romaw_afp_entry* entry);
typedef struct {
    uint32_t owner, group, rights;
} romaw_afp_directory_access;

int32_t romaw_afp_get_directory_access(romaw_afp_session* session, uint16_t volume, uint32_t directory,
                                       const char* path, unsigned length, romaw_afp_directory_access* access);
int32_t romaw_afp_set_directory_access(romaw_afp_session* session, uint16_t volume, uint32_t directory,
                                       const char* path, unsigned length, const romaw_afp_directory_access* access);
/* Four big-endian FPUnixPrivs words. */
enum { ROMAW_AFP_UNIX_PRIVILEGES_SIZE = 16 };
int32_t romaw_afp_get_unix_privileges(romaw_afp_session* session, uint16_t volume, uint32_t directory,
                                     const char* path, unsigned length,
                                     unsigned char privileges[ROMAW_AFP_UNIX_PRIVILEGES_SIZE]);
int32_t romaw_afp_set_unix_privileges(romaw_afp_session* session, uint16_t volume, uint32_t directory,
                                     const char* path, unsigned length,
                                     const unsigned char privileges[ROMAW_AFP_UNIX_PRIVILEGES_SIZE]);
int32_t romaw_afp_map_object_name(romaw_afp_session* session, unsigned kind, const unsigned char* name, uint32_t* id);
int32_t romaw_afp_map_object_id(romaw_afp_session* session, unsigned kind, uint32_t id, unsigned char name[32]);
int32_t romaw_afp_open_fork(romaw_afp_session* session, uint16_t volume, uint32_t directory, const char* name,
                           int resource, unsigned access, uint16_t* fork, uint32_t* fork_length);
int32_t romaw_afp_write_fork(romaw_afp_session* session, uint16_t fork, uint32_t offset, const void* data,
                            unsigned length, unsigned* written);
int32_t romaw_afp_set_fork_size(romaw_afp_session* session, uint16_t fork, int resource, uint32_t size);
int32_t romaw_afp_set_finder_info(romaw_afp_session* session, uint16_t volume, uint32_t directory,
                                 const char* path, unsigned length, const unsigned char info[32]);
int32_t romaw_afp_change_catalog(romaw_afp_session* session, uint16_t volume, uint32_t directory, unsigned command,
                                const char* path, unsigned length, const char* new_name, unsigned new_length,
                                uint32_t* created);
int32_t romaw_afp_open_read_fork(romaw_afp_session* session, uint16_t volume, uint32_t directory, const char* name,
                                 int resource, uint16_t* fork, uint32_t* fork_length);
int32_t romaw_afp_read_fork(romaw_afp_session* session, uint16_t fork, uint32_t offset, void* data, unsigned length,
                            unsigned* received);
int32_t romaw_afp_close_fork(romaw_afp_session* session, uint16_t fork);
romaw_afp_session* romaw_afp_connect_account(uint32_t address, uint16_t port, const char* user, const char* password,
                                              int32_t* error);
int romaw_afp_login_information(const romaw_afp_session* session, uint16_t* method, const char** user);
int romaw_afp_guest_session(const romaw_afp_session* session);
/* Server name in MacRoman and the preferred encrypted login method, if available. */
int romaw_afp_server_login_info(uint32_t address, uint16_t port, char name[256], const char** method);
int romaw_afp_connected(const romaw_afp_session* session);
void romaw_afp_close(romaw_afp_session* session);

unsigned ROMlib_afp_chooser_services(char names[][256], unsigned capacity);
int ROMlib_afp_chooser_endpoint(const char* name, int advertised, uint32_t* address, uint16_t* port);
int ROMlib_afp_chooser_login(void* owner, uint32_t address, uint16_t port, romaw_afp_session** account);
void ROMlib_afp_chooser_remembered(char* endpoint, unsigned capacity);
#endif
