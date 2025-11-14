#ifndef USER_MANAGER_H
#define USER_MANAGER_H

#include <pthread.h>
#include <sqlite3.h>


extern sqlite3* db;

typedef struct {
    char username[50];
    int sockfd;
    int is_active; // 0 = free slot, 1 = in use
} ActiveUser;

#define MAX_CLIENTS 100
extern ActiveUser active_users[MAX_CLIENTS];
extern pthread_mutex_t active_user_lock;

int find_free_slot();
int handle_login(int sockfd, char* buffer);
int handle_get_users(int sockfd);

#endif // USER_MANAGER_H