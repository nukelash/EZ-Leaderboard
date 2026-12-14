#include "leaderboard.h"
#include "raylib.h"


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

void SubmitCallback(int code, void* data) {
    printf("\nsubmit returned code: %i\n", code);
}

int main() {

    InitWindow(600, 300, "Leaderboard Test");
    SetTargetFPS(60);

    Leaderboard l = LoadLeaderboard("c6d104ab6825ee61258ac47da28b5920c39268e7", "mishka");

    bool scores_returned = false;


    while(!WindowShouldClose()) {
        PollLeaderboard(&l);

        if(IsKeyPressed(KEY_A)) {
            GetLeaderboardScores(&l, MyCallback, (void*) &scores_returned);
        }

        if(IsKeyPressed(KEY_S)) {
            SubmitLeaderboardScore(&l, "player", 20, SubmitCallback, NULL);
        }

        BeginDrawing();

            ClearBackground(WHITE);
            DrawText("Press 'a' to fetch scores", 20, 100, 32, scores_returned ? GREEN : RED);
            DrawText("Press 's' to submit a score", 20, 150, 32, BLACK);
        
        EndDrawing();
    }

    return 0;
}