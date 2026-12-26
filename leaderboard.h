#include <curl/curl.h>
#include "sha256.h"

typedef enum {
    PURPLE_TOKEN,
    DREAMLO
} LeaderboardBackend;

typedef struct {
    char name[65]; // purpletoken max is 32, dreamlo is 64 (plus '\0')
    int points;
    char date_time[23];
} LeaderboardEntry;

typedef struct {
    LeaderboardBackend backend;
    char* gamekey;
    char* secret;

    void*  __get_data;
    char*  __get_response;
    size_t __get_response_size;
    void*  __submit_data;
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

/// Initialize your leaderboard.
/// Note: With the Dreamlo backend, gamekey refers to your public code, and secret refers to your private code
Leaderboard LoadLeaderboard(LeaderboardBackend backend, char* gamekey, char* secret);

void UnloadLeaderboard(Leaderboard* l);

void PollLeaderboard(Leaderboard* l);

void GetLeaderboardScores(Leaderboard* l, void (*callback)(LeaderboardEntry*, int, void*), void* data);

void SubmitLeaderboardScore(Leaderboard* l, char* name, int points, void (*callback)(int, void*), void* data);

// CarminetesttestteshowlongcanimakethisnameholycowistheCarminetesttestteshowlongcanimakethisnameholycowisthereactuallynreactuallyn