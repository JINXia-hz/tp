#ifndef GAME_LOGIC_H
#define GAME_LOGIC_H

typedef struct {
    int board[14];  // 0-5: Player0, 6: Player0 score, 7-12: Player1, 13: Player1 score
    int current_player; // 0 or 1
} GameState;

int is_valid_move(GameState* game, int player, int pit);
int make_move(GameState* game, int player, int pit);
int check_game_over(GameState* game);
int get_winner(GameState* game);
void serialize_board(GameState* game, char* buffer);

#endif