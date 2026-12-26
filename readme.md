# EZ Leaderboard
EZ Leaderboard is a simplified, header-only C wrapper for both the Dreamlo and Purple Token leaderboard APIs. It is designed to integrate seamlessly with Raylib, but could easily be used in any C application which needs a simple leaderboard. 

EZ Leaderboard's goal is to let you submit leaderboard entries (containing playername, score, and date/time) and retrieve them, as easily as possible. Here's a tiny example:


```C
#define EZ_LEADERBOARD
#include "leaderboard.h"

#define PUBLIC_KEY "some public key"
#define PRIVATE_KEY "some private key"

void MyCallback(LeaderboardEntry* scores, int num_scores, void* data) {

    for (int i = 0; i < num_scores; i++) {
        printf("Score %i\n", i);
        printf("  name: %s\n", scores[i].name);
        printf("  points: %i\n", scores[i].points);
        printf("  date and time: %s\n", scores[i].date_time);
    }
}

int main() {

    Leaderboard l = LoadLeaderboard(DREAMLO, GAME_KEY, SECRET);
    GetLeaderboardScores(&l, MyCallback, NULL); // initializes a request for your leaderboard entries

    while(1) {
        PollLeaderboard(&l); // waits for the leaderboard entries to return, then calls MyCallback
    }

    return 0;
}
```

## What is Dreamlo? Purple Token?
Dreamlo and Purple Token are both free leaderboard hosting services for hobby games. You will need to choose one to host your leaderboard data. 

**Purple Token** requires making a simple account. The account page has a dashboard, allowing you to view scores easily and delete them if needed. It also encrypts the data being sent. To get started, make an account here: https://purpletoken.com/api.php

**Dreamlo** requires no signup, so is lightning quick and easy to get up and running. It does not encrypt the data and uses http instead of https. You also need to use their API to edit/delete scores on the leaderboard rather than a dashboard (unless you donate). To get started, generate your leaderboard by clicking the purple button here: https://dreamlo.com/

Setting up one of these services will provide you with a public/gamekey and a secret/private key. You use these to initialize EZ Leaderboard.

## Adding to your Project
This is a header-only library! Simply drop `ezleaderboard.h` into your source and include it. Additionally, `#define EZ_LEADERBOARD` before including in exactly one source fie. Lastly, link to libcurl.


## API Overview
The whole API is 5 functions, 2 structs, and an enum.

```C
// Data struct for initilized leaderboard
struct Leaderboard;

// Initialize
Leaderboard LoadLeaderboard(LeaderboardBackend backend, char* gamekey, char* secret);

// De-initialize
void UnloadLeaderboard(Leaderboard* l); 

// Call once (for ex. when game over state is reached) to fetch leaderboard entries from the database
void GetLeaderboardScores(Leaderboard* l, void (*callback)(LeaderboardEntry*, int, void*), void* data); 

// Similarly, call once to submit a leaderboard entry
void SubmitLeaderboardScore(Leaderboard* l, char* name, int points, void (*callback)(int, void*), void* data);  

// Call every frame/game loop. When the leaderboard database has responded to your get/submit requests, this function will trigger the callbacks
void PollLeaderboard(Leaderboard* l);   

// Entry struct returned by GetLeaderboardScores
struct LeaderboardEntry {
    char name[65];
    int points;
    char date_time[23];
};

// Leaderboard backend in use
enum LeaderboardBackend {
    PURPLE_TOKEN,
    DREAMLO
};
```

### Some Do's and Dont's
DONT:
- Call `GetLeaderbooardScores()` or `SubmitLeaderboardScore()` inside the callback to a prior `GetLeaderboardScores()` or `SubmitLeaderboardScore()`. CURL gets mad at these.
- Store your private keys in a public github repository. Anyone with access can moodify your leaderboard!

DO:
- Support the developers of Purple Token and Dreamlo for providing this awesome service