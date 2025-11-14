#include "game_manager.h"
#include "game_logic.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <math.h>

ActiveGame active_games[MAX_GAMES];
pthread_mutex_t active_games_lock = PTHREAD_MUTEX_INITIALIZER;

// 查找游戏槽位
int find_free_game_slot() {
    for (int i = 0; i < MAX_GAMES; i++) {
        if (active_games[i].is_active == 0) return i;
    }
    return -1;
}

// 挑战玩家
int handle_challenge(int challenger_sockfd, char* buffer) {
    char* target_username = buffer + 10;
    target_username[strcspn(target_username, "\n")] = 0;

    int target_sockfd = -1;
    char challenger_username[50];

    pthread_mutex_lock(&active_user_lock);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (!active_users[i].is_active) continue;
        if (strcmp(active_users[i].username, target_username) == 0) {
            target_sockfd = active_users[i].sockfd;
        }
        if (active_users[i].sockfd == challenger_sockfd) {
            strcpy(challenger_username, active_users[i].username);
        }
    }
    pthread_mutex_unlock(&active_user_lock);

    if (target_sockfd == -1) {
        write(challenger_sockfd, "ERROR:UserOffline\n", 18);
        return -1;
    }

    // 检查是否已在游戏中
    pthread_mutex_lock(&active_games_lock);
    for (int i = 0; i < MAX_GAMES; i++) {
        if (active_games[i].is_active) {
            if (active_games[i].playerA_sockfd == target_sockfd || 
                active_games[i].playerB_sockfd == target_sockfd) {
                pthread_mutex_unlock(&active_games_lock);
                write(challenger_sockfd, "ERROR:UserInGame\n", 17);
                return -1;
            }
        }
    }
    pthread_mutex_unlock(&active_games_lock);

    char challenge_msg[100];
    sprintf(challenge_msg, "CHALLENGE_FROM:%s\n", challenger_username);
    write(target_sockfd, challenge_msg, strlen(challenge_msg));
    write(challenger_sockfd, "CHALLENGE_SENT\n", 15);
    return 0;
}

// 处理移动
int handle_move(int sockfd, char* buffer) {
    char* move_data = buffer + 5;
    int pit = atoi(move_data);
    
    char playerA_username_copy[50];
    char playerB_username_copy[50];
    double result_for_playerA = -1.0; // -1.0 表示游戏未结束
    pthread_mutex_lock(&active_games_lock);
    
    // 查找游戏
    ActiveGame* game = NULL;
    int game_idx = -1;
    for (int i = 0; i < MAX_GAMES; i++) {
        if (active_games[i].is_active && 
            (active_games[i].playerA_sockfd == sockfd || 
             active_games[i].playerB_sockfd == sockfd)) {
            game = &active_games[i];
            game_idx = i;
            break;
        }
    }
    
    if (!game) {
        pthread_mutex_unlock(&active_games_lock);
        write(sockfd, "ERROR:NotInGame\n", 16);
        return -1;
    }
    
    // 检查是否是该玩家的回合
    if (game->state.current_player != 
        (game->playerA_sockfd == sockfd ? 0 : 1)) {
        pthread_mutex_unlock(&active_games_lock);
        write(sockfd, "ERROR:NotYourTurn\n", 18);
        return -1;
    }
    
    // 执行移动
    int player = (game->playerA_sockfd == sockfd) ? 0 : 1;
    if (make_move(&game->state, player, pit) < 0) {
        pthread_mutex_unlock(&active_games_lock);
        write(sockfd, "ERROR:InvalidMove\n", 18);
        return -1;
    }
    
    // 广播移动给所有相关方
    char board_msg[256];
    serialize_board(&game->state, board_msg);
    strcat(board_msg, "\n");
    
    write(game->playerA_sockfd, board_msg, strlen(board_msg));
    write(game->playerB_sockfd, board_msg, strlen(board_msg));
    
    // 广播给观察者
    for (int i = 0; i < MAX_SPECTATORS; i++) {
        if (game->spectators[i] != 0) {
            write(game->spectators[i], board_msg, strlen(board_msg));
        }
    }
    
    // 检查游戏结束
    if (check_game_over(&game->state)) {
        int winner = get_winner(&game->state);
        char end_msg[100];
        
        strcpy(playerA_username_copy, game->playerA_username);
        strcpy(playerB_username_copy, game->playerB_username);
        
        if (winner == 0) {
            sprintf(end_msg, "GAME_END:WINNER:%s\n", game->playerA_username);
            result_for_playerA = 1.0; // P-A 获胜
        } else if (winner == 1) {
            sprintf(end_msg, "GAME_END:WINNER:%s\n", game->playerB_username);
            result_for_playerA = 0.0; // P-A 失败
        } else {
            sprintf(end_msg, "GAME_END:DRAW\n");
            result_for_playerA = 0.5; // 平局
        }
        
        write(game->playerA_sockfd, end_msg, strlen(end_msg));
        write(game->playerB_sockfd, end_msg, strlen(end_msg));
        
        // 保存游戏（这在锁内是安全的，因为它不获取其他锁）
        save_game_to_db(game);
        
        // 清理游戏
        game->is_active = 0;
    }
    
    pthread_mutex_unlock(&active_games_lock);
    
    if (result_for_playerA != -1.0) {
        update_elo(playerA_username_copy, playerB_username_copy, result_for_playerA);
    }
    
    return 0;
}

// 接受挑战
int handle_accept(int acceptor_sockfd, char* buffer) {
    char* challenger_username = buffer + 7;
    challenger_username[strcspn(challenger_username, "\n")] = 0;

    int challenger_sockfd = -1;
    char acceptor_username[50];

    pthread_mutex_lock(&active_user_lock);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (!active_users[i].is_active) continue;
        if (strcmp(active_users[i].username, challenger_username) == 0) {
            challenger_sockfd = active_users[i].sockfd;
        }
        if (active_users[i].sockfd == acceptor_sockfd) {
            strcpy(acceptor_username, active_users[i].username);
        }
    }
    pthread_mutex_unlock(&active_user_lock);

    if (challenger_sockfd == -1) {
        write(acceptor_sockfd, "ERROR:ChallengerOffline\n", 24);
        return -1;
    }

    pthread_mutex_lock(&active_games_lock);
    int slot = find_free_game_slot();
    if (slot == -1) {
        pthread_mutex_unlock(&active_games_lock);
        write(acceptor_sockfd, "ERROR:ServerGamesFull\n", 22);
        write(challenger_sockfd, "ERROR:ServerGamesFull\n", 22);
        return -1;
    }

    ActiveGame* game = &active_games[slot];
    game->is_active = 1;
    game->playerA_sockfd = challenger_sockfd;
    game->playerB_sockfd = acceptor_sockfd;
    strcpy(game->playerA_username, challenger_username);
    strcpy(game->playerB_username, acceptor_username);
    
    // 初始化游戏状态
    for (int i = 0; i < 14; i++) {
        game->state.board[i] = (i == 6 || i == 13) ? 0 : 4;
    }
    game->state.current_player = rand() % 2;
    
    // 清空观察者列表
    for (int i = 0; i < MAX_SPECTATORS; i++) {
        game->spectators[i] = 0;
    }
    
    pthread_mutex_unlock(&active_games_lock);

    char start_msg[256];
    serialize_board(&game->state, start_msg);
    char msgA[300], msgB[300];
    sprintf(msgA, "GAME_START:Opponent:%s:%s\n", acceptor_username, start_msg);
    sprintf(msgB, "GAME_START:Opponent:%s:%s\n", challenger_username, start_msg);
    
    write(challenger_sockfd, msgA, strlen(msgA));
    write(acceptor_sockfd, msgB, strlen(msgB));
    
    return 0;
}

// 拒绝挑战
int handle_decline(int acceptor_sockfd, char* buffer) {
    char* challenger_username = buffer + 8;
    challenger_username[strcspn(challenger_username, "\n")] = 0;

    int challenger_sockfd = -1;
    pthread_mutex_lock(&active_user_lock);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (active_users[i].is_active && 
            strcmp(active_users[i].username, challenger_username) == 0) {
            challenger_sockfd = active_users[i].sockfd;
            break;
        }
    }
    pthread_mutex_unlock(&active_user_lock);

    if (challenger_sockfd != -1) {
        char decline_msg[100];
        sprintf(decline_msg, "DECLINE:%s\n", challenger_username);
        write(challenger_sockfd, decline_msg, strlen(decline_msg));
    }
    
    write(acceptor_sockfd, "DECLINE_SENT\n", 13);
    return 0;
}

// 观察游戏
int handle_spectate(int spectator_sockfd, char* buffer) {
    char* target_username = buffer + 9;
    target_username[strcspn(target_username, "\n")] = 0;

    pthread_mutex_lock(&active_games_lock);
    
    // 查找游戏
    ActiveGame* game = NULL;
    for (int i = 0; i < MAX_GAMES; i++) {
        if (active_games[i].is_active &&
            (strcmp(active_games[i].playerA_username, target_username) == 0 ||
             strcmp(active_games[i].playerB_username, target_username) == 0)) {
            game = &active_games[i];
            break;
        }
    }
    
    if (!game) {
        pthread_mutex_unlock(&active_games_lock);
        write(spectator_sockfd, "ERROR:GameNotFound\n", 19);
        return -1;
    }
    
    // 添加观察者
    for (int i = 0; i < MAX_SPECTATORS; i++) {
        if (game->spectators[i] == 0) {
            game->spectators[i] = spectator_sockfd;
            break;
        }
    }
    
    // 发送当前游戏状态
    char board_msg[256];
    serialize_board(&game->state, board_msg);
    strcat(board_msg, "\n");
    write(spectator_sockfd, board_msg, strlen(board_msg));
    
    pthread_mutex_unlock(&active_games_lock);
    return 0;
}

// 处理聊天
int handle_chat(int sockfd, char* buffer) {
    char* chat_msg = buffer + 5;
    
    chat_msg[strcspn(chat_msg, "\n")] = 0;
    
    char sender_username[50] = "Unknown";
    pthread_mutex_lock(&active_user_lock);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (active_users[i].is_active && active_users[i].sockfd == sockfd) {
            strcpy(sender_username, active_users[i].username);
            break;
        }
    }
    pthread_mutex_unlock(&active_user_lock);

    // 检查是否在游戏中
    int in_game = 0;
    int game_index = -1;
    
    pthread_mutex_lock(&active_games_lock);
    for (int i = 0; i < MAX_GAMES; i++) {
        if (active_games[i].is_active &&
            (active_games[i].playerA_sockfd == sockfd || 
             active_games[i].playerB_sockfd == sockfd)) {
            in_game = 1;
            game_index = i;
            break;
        }
    }
    pthread_mutex_unlock(&active_games_lock);

    char full_msg[1024];
    if (in_game) {
        snprintf(full_msg, sizeof(full_msg), "CHAT:%s:%s\n", 
                 sender_username, chat_msg);
        
        pthread_mutex_lock(&active_games_lock);
        // 发送给对手
        if (active_games[game_index].playerA_sockfd != sockfd){
            write(active_games[game_index].playerA_sockfd, full_msg, strlen(full_msg));
        } else {
            write(active_games[game_index].playerB_sockfd, full_msg, strlen(full_msg));
        }

        // 发送给观察者
        for (int j = 0; j < MAX_SPECTATORS; j++) {
            if (active_games[game_index].spectators[j] != 0) {
                write(active_games[game_index].spectators[j], full_msg, strlen(full_msg));
            }
        }
        pthread_mutex_unlock(&active_games_lock);
    } else {
        snprintf(full_msg, sizeof(full_msg), "CHAT_GLOBAL:%s:%s\n", 
                 sender_username, chat_msg);
        
        pthread_mutex_lock(&active_user_lock);
        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (active_users[i].is_active && active_users[i].sockfd != sockfd) {
                write(active_users[i].sockfd, full_msg, strlen(full_msg));
            }
        }
        pthread_mutex_unlock(&active_user_lock);
    }
    
    return 0;
}

// 获取活跃游戏列表
int handle_get_games(int sockfd) {
    char buffer[2048] = "GAMES_LIST:";
    pthread_mutex_lock(&active_games_lock);
    
    for (int i = 0; i < MAX_GAMES; i++) {
        if (active_games[i].is_active) {
            char game_info[100];
            sprintf(game_info, "%s_vs_%s,", active_games[i].playerA_username, 
                    active_games[i].playerB_username);
            strcat(buffer, game_info);
        }
    }
    
    pthread_mutex_unlock(&active_games_lock);
    
    size_t len = strlen(buffer);
    if (len > 11 && buffer[len - 1] == ',') {
        buffer[len - 1] = '\0';
    }
    strcat(buffer, "\n");
    write(sockfd, buffer, strlen(buffer));
    return 0;
}

// 处理玩家退出游戏
int handle_quit_game(int sockfd) {
    pthread_mutex_lock(&active_games_lock);
    
    // 查找游戏
    ActiveGame* game = NULL;
    int game_idx = -1;
    int is_playerA = 0;
    
    for (int i = 0; i < MAX_GAMES; i++) {
        if (active_games[i].is_active) {
            if (active_games[i].playerA_sockfd == sockfd) {
                game = &active_games[i];
                game_idx = i;
                is_playerA = 1;
                break;
            } else if (active_games[i].playerB_sockfd == sockfd) {
                game = &active_games[i];
                game_idx = i;
                is_playerA = 0;
                break;
            }
        }
    }
    
    if (!game) {
        pthread_mutex_unlock(&active_games_lock);
        write(sockfd, "ERROR:NotInGame\n", 16);
        return -1;
    }
    
    // 通知另一方玩家
    char quit_msg[100];
    sprintf(quit_msg, "OPPONENT_QUIT:%s\n", 
            is_playerA ? game->playerA_username : game->playerB_username);
    
    int opponent_sockfd = is_playerA ? game->playerB_sockfd : game->playerA_sockfd;
    write(opponent_sockfd, quit_msg, strlen(quit_msg));
    
    // 通知所有观察者
    for (int i = 0; i < MAX_SPECTATORS; i++) {
        if (game->spectators[i] != 0) {
            write(game->spectators[i], "GAME_ENDED:PlayerQuit\n", 22);
        }
    }
    
    // 退出算认输
    if (is_playerA) {
        update_elo(game->playerB_username, game->playerA_username, 1);
    } else {
        update_elo(game->playerA_username, game->playerB_username, 1);
    }
    
    game->is_active = 0;
    pthread_mutex_unlock(&active_games_lock);
    
    // 通知客户端返回大厅
    write(sockfd, "STATE_CHANGED:MENU\n", 19);
    return 0;
}

// 停止观赛
int handle_stop_spectate(int sockfd) {
    pthread_mutex_lock(&active_games_lock);
    
    int found = 0;
    for (int i = 0; i < MAX_GAMES; i++) {
        if (active_games[i].is_active) {
            for (int j = 0; j < MAX_SPECTATORS; j++) {
                if (active_games[i].spectators[j] == sockfd) {
                    active_games[i].spectators[j] = 0;
                    found = 1;
                }
            }
        }
    }
    
    pthread_mutex_unlock(&active_games_lock);
    
    if (found) {
        write(sockfd, "STATE_CHANGED:MENU\n", 19);
        return 0;
    } else {
        write(sockfd, "ERROR:NotSpectating\n", 20);
        return -1;
    }
}


// 保存游戏到数据库
void save_game_to_db(ActiveGame* game) {
    char board_str[200] = "";
    for (int i = 0; i < 14; i++) {
        char temp[10];
        sprintf(temp, "%d,", game->state.board[i]);
        strcat(board_str, temp);
    }
    
    sqlite3_stmt* stmt;
    char* sql = "INSERT INTO games (playerA, playerB, winner, board_state) VALUES (?, ?, ?, ?);";
    
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, 0) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, game->playerA_username, -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt, 2, game->playerB_username, -1, SQLITE_STATIC);
        
        int winner = get_winner(&game->state);
        const char* winner_name = (winner == 0) ? game->playerA_username : 
                                  (winner == 1) ? game->playerB_username : "DRAW";
        sqlite3_bind_text(stmt, 3, winner_name, -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt, 4, board_str, -1, SQLITE_STATIC);
        
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    }
}

// 更新ELO评分
void update_elo(const char* winner, const char* loser, double result) {
    pthread_mutex_lock(&active_user_lock);
    
    int winner_elo = 1200, loser_elo = 1200;
    sqlite3_stmt* stmt;
    
    // 获取当前ELO
    sqlite3_prepare_v2(db, "SELECT elo FROM users WHERE username = ?", -1, &stmt, 0);
    sqlite3_bind_text(stmt, 1, winner, -1, SQLITE_STATIC);
    if (sqlite3_step(stmt) == SQLITE_ROW) winner_elo = sqlite3_column_int(stmt, 0);
    sqlite3_finalize(stmt);
    
    sqlite3_prepare_v2(db, "SELECT elo FROM users WHERE username = ?", -1, &stmt, 0);
    sqlite3_bind_text(stmt, 1, loser, -1, SQLITE_STATIC);
    if (sqlite3_step(stmt) == SQLITE_ROW) loser_elo = sqlite3_column_int(stmt, 0);
    sqlite3_finalize(stmt);
    
    // ELO计算
    double expected_w = 1.0 / (1.0 + pow(10, (loser_elo - winner_elo) / 400.0));
    double expected_l = 1.0 / (1.0 + pow(10, (winner_elo - loser_elo) / 400.0));
    
    int new_winner_elo = winner_elo + 32 * (result - expected_w);
    int new_loser_elo = loser_elo + 32 * ((1 - result) - expected_l);
    
    // 更新数据库
    sqlite3_prepare_v2(db, "UPDATE users SET elo = ? WHERE username = ?", -1, &stmt, 0);
    sqlite3_bind_int(stmt, 1, new_winner_elo);
    sqlite3_bind_text(stmt, 2, winner, -1, SQLITE_STATIC);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    
    sqlite3_prepare_v2(db, "UPDATE users SET elo = ? WHERE username = ?", -1, &stmt, 0);
    sqlite3_bind_int(stmt, 1, new_loser_elo);
    sqlite3_bind_text(stmt, 2, loser, -1, SQLITE_STATIC);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    
    pthread_mutex_unlock(&active_user_lock);
}