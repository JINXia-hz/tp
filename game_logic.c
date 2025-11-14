#include "game_logic.h"
#include <stdio.h>
#include <string.h>

// 获取玩家视角的坑位索引
static int get_player_pit(int player, int pit) {
    return player == 0 ? pit : pit + 7;
}

static int _internal_do_move(GameState* game, int player, int pit) {
    int actual_pit = get_player_pit(player, pit);
    int seeds = game->board[actual_pit];
    game->board[actual_pit] = 0;
    
    int current_pit = actual_pit;
    
    while (seeds > 0) {
        current_pit = (current_pit + 1) % 14; // 移动到下一个位置

        if (current_pit == 6 || current_pit == 13) {
            continue; 
        }

        if (current_pit == actual_pit) {
            continue; 
        }

        game->board[current_pit]++;
        seeds--; 
    }
    
    int captured = 0;
    // 检查玩家0是否在玩家1的领土上触发了捕获
    if (player == 0 && (current_pit >= 7 && current_pit <= 12)) {
        while (game->board[current_pit] == 2 || game->board[current_pit] == 3) {
            captured += game->board[current_pit];
            game->board[current_pit] = 0;
            current_pit--; // 向后移动
            if (current_pit < 7) break; 
        }
    }
    // 反向检查玩家1是否在玩家0的领土上触发了捕获
    else if (player == 1 && (current_pit >= 0 && current_pit <= 5)) {
        while (game->board[current_pit] == 2 || game->board[current_pit] == 3) {
            captured += game->board[current_pit];
            game->board[current_pit] = 0;
            current_pit--; // 向后移动
            if (current_pit < 0) break; // 停止在对手领土的边界
        }
    }

    // 将捕获的种子放入玩家的计分坑
    if (player == 0) {
        game->board[6] += captured;
    } else {
        game->board[13] += captured;
    }
    
    game->current_player = 1 - player;
    return 0;
}


int is_valid_move(GameState* game, int player, int pit) {
    if (pit < 0 || pit > 5) return 0;
    int actual_pit = get_player_pit(player, pit);
    if (game->board[actual_pit] == 0) return 0;
    
    GameState test_game = *game;
    
    _internal_do_move(&test_game, player, pit); 
    
    int opponent = 1 - player;
    int opponent_has_seeds = 0;
    for (int i = 0; i < 6; i++) {
        if (test_game.board[get_player_pit(opponent, i)] > 0) {
            opponent_has_seeds = 1;
            break;
        }
    }
    
    return opponent_has_seeds;
}

// 执行移动并更新游戏状态
int make_move(GameState* game, int player, int pit) {
    if (!is_valid_move(game, player, pit)) return -1;
    return _internal_do_move(game, player, pit);
}

// 检查游戏是否结束
int check_game_over(GameState* game) {
    if (game->board[6] >= 25 || game->board[13] >= 25) {
        return 1; // 游戏因分数决出胜负而结束
    }

    int player0_empty = 1, player1_empty = 1;
    for (int i = 0; i < 6; i++) {
        if (game->board[i] > 0) player0_empty = 0;
        if (game->board[i + 7] > 0) player1_empty = 0;
    }
    
    return player0_empty || player1_empty; // 游戏因棋盘清空而结束
}

// 获取胜者
int get_winner(GameState* game) {
    
    int remaining0 = 0, remaining1 = 0;
    for (int i = 0; i < 6; i++) {
        remaining0 += game->board[i];
        remaining1 += game->board[i + 7];
    }
    game->board[6] += remaining0;
    game->board[13] += remaining1;
    
    for (int i = 0; i < 6; i++) {
        game->board[i] = 0;
        game->board[i + 7] = 0;
    }
    
    if (game->board[6] > game->board[13]) return 0;
    if (game->board[13] > game->board[6]) return 1;
    return -2; // 平局
}

// 序列化游戏板
void serialize_board(GameState* game, char* buffer) {
    sprintf(buffer, "BOARD:%d", game->board[0]);
    for (int i = 1; i < 14; i++) {
        sprintf(buffer + strlen(buffer), ",%d", game->board[i]);
    }
    sprintf(buffer + strlen(buffer), ":TURN:%d", game->current_player);
}