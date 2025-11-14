#ifndef GAME_MANAGER_H
#define GAME_MANAGER_H

#include "user_manager.h"
#include "game_logic.h"

#define MAX_GAMES 50
#define MAX_SPECTATORS 10

typedef struct {
    int is_active;
    int playerA_sockfd;
    int playerB_sockfd;
    char playerA_username[50];
    char playerB_username[50];
    GameState state;
    int spectators[MAX_SPECTATORS];
} ActiveGame;

extern ActiveGame active_games[MAX_GAMES];
extern pthread_mutex_t active_games_lock;

int handle_challenge(int challenger_sockfd, char* buffer);
int handle_accept(int acceptor_sockfd, char* buffer);
int handle_decline(int acceptor_sockfd, char* buffer);
int handle_move(int sockfd, char* buffer);
int handle_spectate(int sockfd, char* buffer);
int handle_chat(int sockfd, char* buffer);
int handle_get_games(int sockfd);
int handle_quit_game(int sockfd);
int handle_stop_spectate(int sockfd);
int find_free_game_slot();
void save_game_to_db(ActiveGame* game);
void update_elo(const char* winner, const char* loser, double result);

#endif