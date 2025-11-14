#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include "user_manager.h"
#include <sqlite3.h>

ActiveUser active_users[MAX_CLIENTS];
pthread_mutex_t active_user_lock = PTHREAD_MUTEX_INITIALIZER;

int find_free_slot() {
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (active_users[i].is_active == 0) {
            return i;
        }
    }
    return -1;
}

int handle_login(int sockfd, char* buffer) {
    // 解析用户名
    char* username = buffer + 6; 
    username[strcspn(username, "\n")] = 0;
    // 连接数据库
    sqlite3_stmt* stmt; 
    char* sql_select = "SELECT id FROM users WHERE username = ?;";

    // 1. 准备语句 (编译 SQL)
    if (sqlite3_prepare_v2(db, sql_select, -1, &stmt, 0) != SQLITE_OK) {
        fprintf(stderr, "SQL error (prepare select): %s\n", sqlite3_errmsg(db));
        write(sockfd, "ERROR:LoginFailed\n", 18);
        return -1;
    }

    // 2. 绑定参数
    sqlite3_bind_text(stmt, 1, username, -1, SQLITE_STATIC);

    // 3. 执行语句
    int step_result = sqlite3_step(stmt);

    if (step_result == SQLITE_ROW) {
        // 用户已存在
        write(sockfd, "ERROR:UserExists\n", 17);
        sqlite3_finalize(stmt); // 必须销毁语句
        return -1;
    
    } else if (step_result != SQLITE_DONE) {
        // 发生其他错误
        fprintf(stderr, "SQL error (step select): %s\n", sqlite3_errmsg(db));
        write(sockfd, "ERROR:LoginFailed\n", 18);
        sqlite3_finalize(stmt);
        return -1;
    }
    
    // 用户不存在
    sqlite3_finalize(stmt);

    char* sql_insert = "INSERT INTO users (username, elo) VALUES (?, ?);";
    
    // 1. 准备新语句
    if (sqlite3_prepare_v2(db, sql_insert, -1, &stmt, 0) != SQLITE_OK) {
        fprintf(stderr, "SQL error (prepare insert): %s\n", sqlite3_errmsg(db));
        write(sockfd, "ERROR:LoginFailed\n", 18);
        return -1;
    }

    // 2. 绑定参数
    sqlite3_bind_text(stmt, 1, username, -1, SQLITE_STATIC); // 绑定 username
    sqlite3_bind_int(stmt, 2, 1200); // 绑定默认 ELO 1200

    // 3. 执行
    if (sqlite3_step(stmt) != SQLITE_DONE) {
        fprintf(stderr, "SQL error (step insert): %s\n", sqlite3_errmsg(db));
        write(sockfd, "ERROR:LoginFailed\n", 18);
        sqlite3_finalize(stmt);
        return -1;
    }

    // 4. 销毁语句
    sqlite3_finalize(stmt);
    
    // *** 数据库工作完成 ***

    pthread_mutex_lock(&active_user_lock); // 锁定活动列表
    
    int slot = find_free_slot();
    if (slot == -1) {
        write(sockfd, "ERROR:ServerFull\n", 17);
        pthread_mutex_unlock(&active_user_lock); 
    } else {
        active_users[slot].is_active = 1;
        active_users[slot].sockfd = sockfd;
        strcpy(active_users[slot].username, username);
        
        pthread_mutex_unlock(&active_user_lock); // 解锁活动列表
        
        printf("User logged in: %s on slot %d\n", username, slot);
        write(sockfd, "LOGIN_OK\n", 9);
    }
    
    return 0;
}

int handle_get_users(int sockfd){
    pthread_mutex_lock(&active_user_lock);

    char buffer[1024] = "USERS_LIST:";
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (active_users[i].is_active) {
            strcat(buffer, active_users[i].username);
            strcat(buffer, ",");
        }
    }
    pthread_mutex_unlock(&active_user_lock); // 解锁

    size_t len = strlen(buffer);
    if (len > 0 && buffer[len - 1] == ',') {
        buffer[len - 1] = '\0';
    }
    write(sockfd, buffer, strlen(buffer));
    return 0;
}