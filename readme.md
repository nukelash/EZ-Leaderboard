# EZ Leaderboard
EZ Leaderboard is a simplified C wrapper for both the Dreamlo and Purple Token leaderboard APIs. It is designed to integrate seamlessly with Raylib, but could easily be used in any C application which needs a simple leaderboard. 

EZ Leaderboard's goal is to let you submit leaderboard entries (containing playername, score, and date/time) and retrieve them, as easily as possible. Here's a tiny example:


```C
#include "leaderboard.h"

#define GAME_KEY "some game key"
#define SECRET "some secret"

void MyCallback(LeaderboardEntry* scores, int num_scores, void* data) {

    for (int i = 0; i < num_scores; i++) {
        printf("Score %i\n", i);
        printf("  name: %s\n", scores[i].name);
        printf("  points: %i\n", scores[i].points);
        printf("  date and time: %s\n", scores[i].date_time);
    }
}

int main() {

    Leaderboard l = LoadLeaderboard(GAME_KEY, SECRET);
    GetLeaderboardScores(&l, MyCallback); // initializes a request for your leaderboard entries

    while(1) {
        PollLeaderboard(&l); // waits for the leaderboard entries to return, then calls MyCallback
    }

    return 0;
}
```

## What is Dreamlo? Purple Token?
Dreamlo and Purple Token are both free leaderboard hosting services for hobby games. You will need to choose one to host your leaderboard data. Dreamlo requires no signup, so is lightning quick and easy to get up and running. Purple Token requires making a simple account first. Purple Token's account page also has a nice dashboard, allowing you to view scores easily and delete them if needed. It also encrypts the data being sent. Dreamlo does not encrypt the data, and you need to use the their API to edit/delete scores on the leaderboard. ~~maybe incorrect

## API

```
code example
```