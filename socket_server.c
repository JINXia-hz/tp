#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <signal.h>
#include <pthread.h>
#include "user_manager.h"
#include "game_manager.h"
#include <sqlite3.h>
#include <time.h>

sqlite3* db;

void* handle_client(void* arg) {
    int newsockfd = *(int*)arg;
    free(arg);
    pthread_detach(pthread_self());
    char buffer[1024];
    int n;

    while ((n = read(newsockfd, buffer, 1023)) > 0) {
        buffer[n] = '\0';
        
        // 命令分发
        if (strncmp(buffer, "LOGIN:", 6) == 0) {
            handle_login(newsockfd, buffer);
        } else if (strncmp(buffer, "GET_USERS", 9) == 0) {
            handle_get_users(newsockfd);
        } else if (strncmp(buffer, "CHALLENGE:", 10) == 0) {
            handle_challenge(newsockfd, buffer);
        } else if (strncmp(buffer, "ACCEPT:", 7) == 0) {
            handle_accept(newsockfd, buffer);
        } else if (strncmp(buffer, "DECLINE:", 8) == 0) {
            handle_decline(newsockfd, buffer);
        } else if (strncmp(buffer, "MOVE:", 5) == 0) {
            handle_move(newsockfd, buffer);
        } else if (strncmp(buffer, "CHAT:", 5) == 0) {
            handle_chat(newsockfd, buffer);
        } else if (strncmp(buffer, "SPECTATE:", 9) == 0) {
            handle_spectate(newsockfd, buffer);
        } else if (strncmp(buffer, "GET_GAMES", 9) == 0) {
            handle_get_games(newsockfd);
        } else if (strncmp(buffer, "QUIT_GAME", 9) == 0) {
            handle_quit_game(newsockfd);
        } else if (strncmp(buffer, "STOP_SPECTATE", 13) == 0) {
            handle_stop_spectate(newsockfd);
        } else {
            write(newsockfd, "ERROR:UnknownCommand\n", 21);
        }
    }

    // 客户端断开处理
    printf("\nClient disconnected. Closing connection.\n");
    close(newsockfd);
    
    // 1. 从活跃用户列表中移除
    pthread_mutex_lock(&active_user_lock);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (active_users[i].is_active && active_users[i].sockfd == newsockfd) {
            active_users[i].is_active = 0;
            printf("User %s removed from active list.\n", active_users[i].username);
            break;
        }
    }
    pthread_mutex_unlock(&active_user_lock);
    
    // 准备 ELO 更新
    char winner_for_elo[50];
    char loser_for_elo[50];
    int elo_to_update = 0;

    // 2. 清理游戏和观察者身份
    pthread_mutex_lock(&active_games_lock);
    for (int i = 0; i < MAX_GAMES; i++) {
        if (active_games[i].is_active == 0) continue;

        char game_end_msg[150];
        int opponent_sockfd = -1;
        const char *winner_username = NULL;
        const char *loser_username = NULL;

        // 检查断开连接的是否是玩家 A
        if (active_games[i].playerA_sockfd == newsockfd) {
            opponent_sockfd = active_games[i].playerB_sockfd;
            winner_username = active_games[i].playerB_username;
            loser_username = active_games[i].playerA_username;
            sprintf(game_end_msg, "GAME_ABORTED:Opponent %s disconnected. You win!\n", loser_username);
        }
        // 检查断开连接的是否是玩家 B
        else if (active_games[i].playerB_sockfd == newsockfd) {
            opponent_sockfd = active_games[i].playerA_sockfd;
            winner_username = active_games[i].playerA_username;
            loser_username = active_games[i].playerB_username;
            sprintf(game_end_msg, "GAME_ABORTED:Opponent %s disconnected. You win!\n", loser_username);
        }

        // 如果是玩家断开连接
        if (opponent_sockfd != -1) {
            printf("Game between %s and %s terminated due to disconnect.\n",
                   active_games[i].playerA_username, active_games[i].playerB_username);
            
            // 1. 通知对手
            write(opponent_sockfd, game_end_msg, strlen(game_end_msg));
            
            // 2. 标记 ELO 更新（在锁外执行）
            strcpy(winner_for_elo, winner_username);
            strcpy(loser_for_elo, loser_username);
            elo_to_update = 1;
            
            // 3. 通知所有观察者
            for (int j = 0; j < MAX_SPECTATORS; j++) {
                if (active_games[i].spectators[j] != 0 && active_games[i].spectators[j] != newsockfd) {
                    write(active_games[i].spectators[j], game_end_msg, strlen(game_end_msg));
                }
            }

            // 4. 清理游戏槽位
            active_games[i].is_active = 0;
        }
        // 如果只是观察者断开连接
        else {
            for (int j = 0; j < MAX_SPECTATORS; j++) {
                if (active_games[i].spectators[j] == newsockfd) {
                    active_games[i].spectators[j] = 0;
                    printf("Removed spectator from game %d\n", i);
                    break; 
                }
            }
        }
    }
    pthread_mutex_unlock(&active_games_lock); 
    
    if (elo_to_update) {
        update_elo(winner_for_elo, loser_for_elo, 1.0);
    }
    
    return NULL;
}

int main(int argc, char** argv) {
    int sockfd, newsockfd;
    socklen_t clilen;
    struct sockaddr_in cli_addr, serv_addr;

    if (argc != 2) {
        printf("usage: socket_server port\n");
        exit(0);
    }

    printf("server starting...\n");
    srand(time(NULL)); // 初始化随机数

    // 创建socket
    sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0) {
        printf("impossible d'ouvrir le socket\n");
        exit(0);
    }

    // 绑定
    bzero((char*) &serv_addr, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    serv_addr.sin_port = htons(atoi(argv[1]));
    
    if (bind(sockfd, (struct sockaddr*)&serv_addr, sizeof(serv_addr)) < 0) {
        printf("impossible de faire le bind\n");
        exit(0);
    }

    listen(sockfd, 10);

    // 初始化数据库
    if (sqlite3_open("awale.db", &db)) {
        fprintf(stderr, "Can't open database: %s\n", sqlite3_errmsg(db));
        exit(1);
    }
    
    // 创建表
    char* err_msg = 0;
    char* sql = "CREATE TABLE IF NOT EXISTS users ("
                "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                "username TEXT NOT NULL UNIQUE,"
                "elo INTEGER DEFAULT 1200);"
                
                "CREATE TABLE IF NOT EXISTS games ("
                "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                "playerA TEXT, playerB TEXT, winner TEXT,"
                "board_state TEXT, timestamp DATETIME DEFAULT CURRENT_TIMESTAMP);";
    
    if (sqlite3_exec(db, sql, 0, 0, &err_msg) != SQLITE_OK) {
        fprintf(stderr, "SQL error: %s\n", err_msg);
        sqlite3_free(err_msg);
        exit(1);
    }
    
    printf("Database ready. Accepting connections...\n");

    // 主循环
    clilen = sizeof(cli_addr);
    while (1) {
        newsockfd = accept(sockfd, (struct sockaddr*) &cli_addr, &clilen);
        if (newsockfd < 0) {
            printf("accept error\n");
            continue;
        }
        printf("connection accepted\n");
        
        pthread_t thread_id;
        int* client_sock_ptr = malloc(sizeof(int));
        *client_sock_ptr = newsockfd;
        if (pthread_create(&thread_id, NULL, handle_client, (void*)client_sock_ptr) < 0) {
            perror("could not create thread");
            close(newsockfd);
            free(client_sock_ptr);
        }
    }
    return 1;
}