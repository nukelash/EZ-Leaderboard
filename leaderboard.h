#include <curl/curl.h>
#include "sha256.h"

typedef enum {
    PURPLE_TOKEN,
    DREAMLO
} LeaderboardBackend;

typedef struct {
    char name[33]; // 32 max len + '\0'
    int points;
    char date_time[20]; //dreamlo will need more bc it delivers date and time in a different format (AM/PM)
    //dreamlo also returns every field, and if a field is blank, will return 2 dliminators in a row. This will cause issues with strtok, which treats a double deliminator as a single. So should probably fill unused fields with 0 or something and just ignore them on retrieval
} LeaderboardEntry;

typedef struct {
    char* gamekey;
    char* secret;

    void* __get_data;
    char*  __get_response;
    size_t __get_response_size;
    void* __submit_data;
    char*  __submit_response;
    size_t __submit_response_size;

    CURLM* __curl_multi;
    CURL*  __curl_submit_score;
    CURL*  __curl_get_scores;

    void (*get_callback)(LeaderboardEntry*, int, void*);
    void (*submit_callback)(int, void*);

    SHA256_CTX* __sha_ctx; // could potentially not be a pointer -- less memory to track

} Leaderboard;

static size_t __get_callback(void* contents, size_t size, size_t nmemb, void* userp);

static size_t __submit_callback(void* contents, size_t size, size_t nmemb, void* userp);

char* __base64_encode(const char *input, size_t len);

Leaderboard LoadLeaderboard(char* gamekey, char* secret);

void UnloadLeaderboard(Leaderboard* l);

void PollLeaderboard(Leaderboard* l);

void GetLeaderboardScores(Leaderboard* l, void (*callback)(LeaderboardEntry*, int, void*), void* data);

void SubmitLeaderboardScore(Leaderboard* l, char* name, int points, void (*callback)(int, void*), void* data);