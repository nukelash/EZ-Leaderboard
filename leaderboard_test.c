#define EZ_LEADERBOARD
#include "ezleaderboard.h"
#include "raylib.h"

#define PURPLETOKEN_GAMEKEY "c6d104ab6825ee61258ac47da28b5920c39268e7"
#define PURPLETOKEN_SECRET "mishka"
#define DREAMLO_PUBLIC_KEY "6b1f40478f40bb1b94e654fe"
#define DREAMLO_PRIVATE_KEY "MUEwfMQ9MkqWpHHKLZNaDg5qZS-uX6ek-htFGbTx-G0A"


void MyCallback(LeaderboardEntry* scores, int num_scores, void* data) {

    bool* scores_returned = (bool*) data;
    *scores_returned = true;

    for (int i = 0; i < num_scores; i++) {
        printf("Score %i\n", i);
        printf("  name: %s\n", scores[i].name);
        printf("  points: %i\n", scores[i].points);
        printf("  date and time: %s\n", scores[i].date_time);
    }
}

void SubmitCallback(int error, void* data) {
    // if (error) {
        printf("\nsubmit returned error: %i\n", error);
        bool* b = (bool*) data;
        *b = true;
    // }
    
}

int main() {

    InitWindow(600, 600, "Leaderboard Test");
    SetTargetFPS(60);

    Leaderboard l_pt = LoadLeaderboard(PURPLE_TOKEN, PURPLETOKEN_GAMEKEY, PURPLETOKEN_SECRET);

    Leaderboard l_dl = LoadLeaderboard(DREAMLO, DREAMLO_PUBLIC_KEY, DREAMLO_PRIVATE_KEY);

    bool pt_scores_returned = false;
    bool pt_submission_succeeded = false;
    bool dl_scores_returned = false;
    bool dl_submission_succeeded = false;


    while(!WindowShouldClose()) {
        PollLeaderboard(&l_pt);
        PollLeaderboard(&l_dl);

        if(IsKeyPressed(KEY_A)) {
            GetLeaderboardScores(&l_pt, MyCallback, (void*) &pt_scores_returned);
        }

        if(IsKeyPressed(KEY_S)) {
            SubmitLeaderboardScore(&l_pt, "player", 20, SubmitCallback, (void*) &pt_submission_succeeded);
        }

        if(IsKeyPressed(KEY_K)) {
            GetLeaderboardScores(&l_dl, MyCallback, (void*) &dl_scores_returned);
        }

        if(IsKeyPressed(KEY_L)) {
            SubmitLeaderboardScore(&l_dl, "player", 20, SubmitCallback, (void*) &dl_submission_succeeded);
        }

        BeginDrawing();

            ClearBackground(WHITE);
            DrawText("Press 'a' to fetch purpletoken scores", 20, 100, 32, pt_scores_returned ? GREEN : RED);
            DrawText("Press 's' to submit a purpletoken score", 20, 150, 32, pt_submission_succeeded? GREEN : RED);

            DrawText("Press 'k' to fetch dreamlo scores", 20, 250, 32, dl_scores_returned ? GREEN : RED);
            DrawText("Press 'l' to submit a dreamlo score", 20, 300, 32, dl_submission_succeeded? GREEN : RED);
        
        EndDrawing();
    }

    return 0;
}