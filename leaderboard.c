#include "leaderboard.h"
#include "stdio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


static size_t __get_callback(void* contents, size_t size, size_t nmemb, void* userp) {

    printf("\nhello\n");

    size_t packet_size = size * nmemb;

    Leaderboard* l = (Leaderboard*) userp;
    

    char* tmp = realloc(l->__get_response, l->__get_response_size+packet_size);

    if (tmp == NULL) {
        printf("ERROR allocating in callback\n");
        return 0;
    }
    l->__get_response = tmp;
    

    // TODO: if the response begins with <!DOCTYPE html> it's likely that you've sent too many requests too quickly from this IP, and we should report that

    printf("%s\n", (char*) contents);
    for (int i = 0; i < nmemb; i++) {
        printf("%c", ((char*)contents)[i]);
    }

    memcpy(l->__get_response+(l->__get_response_size), contents, packet_size);

    l->__get_response_size += packet_size;
    l->__get_response[l->__get_response_size] = '\0';

    for (int i = 0; i < l->__get_response_size; i++) {
        printf("%c", l->__get_response[i]);
    }

    return packet_size;
}

size_t __submit_callback(void* contents, size_t size, size_t nmemb, void* userp) {
    Leaderboard* l = (Leaderboard*) userp;
    size_t packet_size = size * nmemb;

    //unlike the get callback, we can do this here because we know a submit request will only return a single number, i.e. the response will not be split among many packets.
    // this maybe would not be the case if using dreamlo instead of purpletoken
    for (int i = 0; i < nmemb; i++) {
        printf("%c", ((char*)contents)[i]);
    }
    printf("\n");

    // error check
    int error_code;
    if (l->backend == PURPLE_TOKEN) {
        // purple token returns 1 on success, but we want it to return 0 for the user facing callback
        if (atoi(contents) == 1) {
            error_code = 0;
        }
        else {
            error_code = atoi(contents);
        }
    }
    else if (l->backend == DREAMLO) {
        char ret[3] = {((char*)contents)[0], ((char*)contents)[1], '\0'};
        if (strcmp(ret, "OK")) { //not equal
            error_code = 1;
        }
        else {
            error_code = 0;
        }
    }

    l->submit_callback(error_code, (void*) l->__submit_data);
    

    return packet_size;
}


char* __base64_encode(const char *input, size_t len) {
    static const char b64_table[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

    // Calculate output size: 4 chars per 3 input bytes (rounded up) + 1 for null terminator
    size_t out_len = 4 * ((len + 2) / 3);
    char *output = malloc(out_len + 1);
    if (!output) return NULL;

    const unsigned char *data = (const unsigned char *)input;
    size_t i = 0, j = 0;

    while (i < len) {
        // Read up to 3 bytes, padding missing bytes with 0
        unsigned int octet_a = i < len ? data[i++] : 0;
        unsigned int octet_b = i < len ? data[i++] : 0;
        unsigned int octet_c = i < len ? data[i++] : 0;

        // Combine 3 bytes into a 24-bit integer
        unsigned int triple = (octet_a << 16) | (octet_b << 8) | octet_c;

        // Extract four 6-bit indices and map to Base64 characters
        output[j++] = b64_table[(triple >> 18) & 0x3F];
        output[j++] = b64_table[(triple >> 12) & 0x3F];
        output[j++] = b64_table[(triple >> 6)  & 0x3F];
        output[j++] = b64_table[triple         & 0x3F];
    }

    // Add '=' padding if input length is not a multiple of 3
    size_t mod = len % 3;
    if (mod == 1) {
        output[out_len - 1] = '=';
        output[out_len - 2] = '=';
    } else if (mod == 2) {
        output[out_len - 1] = '=';
    }

    output[out_len] = '\0';
    return output;
}

Leaderboard LoadLeaderboard(LeaderboardBackend backend, char* gamekey, char* secret) {

    Leaderboard l;

    // if (backend != PURPLE_TOKEN) {
    //     printf("Error: Backend not yet implemented.\n");
    //     return l;
    // }

    l.backend = backend;
    l.gamekey = gamekey;
    l.secret = secret;

    curl_global_init(CURL_GLOBAL_DEFAULT);
    l.__curl_multi = curl_multi_init();
    printf("Multi in load: %p\n", l.__curl_multi);

    l.__sha_ctx = (SHA256_CTX*) malloc(sizeof(SHA256_CTX));
    // sha256_init(l.__sha_ctx);

    return l;
}

void UnloadLeaderboard(Leaderboard* l) {
    free(l->__sha_ctx);

    curl_multi_cleanup(l->__curl_multi);
    curl_global_cleanup();
}

void PollLeaderboard(Leaderboard* l) {
    int num_handles;
    CURLMcode res_m = curl_multi_perform(l->__curl_multi, &num_handles);

    if (res_m != CURLM_OK) {
        fprintf(stderr, "curl_multi error: %s\n", curl_multi_strerror(res_m));
        return;
    }

    // Check if any individual transfer finished
    CURLMsg *msg;
    int msgs_left;
    while ((msg = curl_multi_info_read(l->__curl_multi, &msgs_left))) {

        printf("\n curl handles \n");
        printf("get: %p\nsubmit: %p\ndone: %p\n\n", l->__curl_get_scores, l->__curl_submit_score, msg->easy_handle);

        if (msg->msg == CURLMSG_DONE) {
            CURL *done_handle = msg->easy_handle;

            CURLcode res = msg->data.result;

            if (res != CURLE_OK) {
                fprintf(stderr, "curl_multi error: %s\n", curl_easy_strerror(res));
            }
            else if (done_handle == l->__curl_get_scores) {
                printf("get request completed: %p\n", done_handle);

                // Instead, parse using strtok and csv. The responses are simple enough to justify this, and it would remove the jsmn dependency
                LeaderboardEntry* entries = NULL;//(Score*) malloc(sizeof(Score)*num_scores);
                int score_idx = 0;
                if (l->backend == PURPLE_TOKEN) {
                    
                    printf("response: %s\n", (char*)l->__get_response);

                    const char* deliminator = ",";
                    char* token = strtok(l->__get_response, deliminator);
                    while (token != NULL) {
                        entries = (LeaderboardEntry*) realloc(entries, sizeof(LeaderboardEntry) * (score_idx+1));
                        // scores[score_idx].name = (char*) malloc()
                        strcpy(entries[score_idx].name, token);
                        token = strtok(NULL, deliminator);
                        entries[score_idx].points = atoi(token);

                        token = strtok(NULL, deliminator);
                        strcpy(entries[score_idx].date_time, token);
                        // printf("Score %i\n", score_idx);
                        // printf(" name: %s\n", scores[score_idx].name);
                        // printf(" points: %i\n", scores[score_idx].points);

                        score_idx++;

                        token = strtok(NULL, deliminator);
                    }
                }
                else if (l->backend == DREAMLO) {
                    const char* deliminator = "|";
                    char* token = strtok(l->__get_response, deliminator);
                    // printf("tokens:\n");
                    while (token != NULL) {
                        entries = (LeaderboardEntry*) realloc(entries, sizeof(LeaderboardEntry) * (score_idx+1));
                        // scores[score_idx].name = (char*) malloc()
                        strcpy(entries[score_idx].name, token);
                        token = strtok(NULL, deliminator);
                        // printf("%s\n", token);
                        entries[score_idx].points = atoi(token);

                        token = strtok(NULL, deliminator); //seconds
                        token = strtok(NULL, deliminator); //text
                        token = strtok(NULL, deliminator);
                        // printf("d %s\n", token);
                        strcpy(entries[score_idx].date_time, token);
                        // token = strtok(NULL, deliminator);

                        // token = strtok(NULL, deliminator); //idx
                        // printf("Score %i\n", score_idx);
                        // printf(" name: %s\n", scores[score_idx].name);
                        // printf(" points: %i\n", scores[score_idx].points);

                        score_idx++;

                        token = strtok(NULL, "\n");
                        token = strtok(NULL, deliminator);
                        // printf(". %s\n", token);
                    }
                }

                l->get_callback(entries, score_idx, (void*) l->__get_data);
                free(l->__get_response);
                
                curl_easy_cleanup(l->__curl_get_scores);
                l->__curl_get_scores = NULL;
            } 
            else {
                printf("some other request completed\n");
            }

            curl_multi_remove_handle(l->__curl_multi, done_handle);
            curl_easy_cleanup(done_handle);
        }
    }
}

void GetLeaderboardScores(Leaderboard* l, void (*callback)(LeaderboardEntry*, int, void*), void* data) {

    //TODO: first check if the get curl is in use! if it is return early. same goes for the submit curl

    printf("Multi in get: %p\n", l->__curl_multi);

    // first assign callback
    l->get_callback = callback;
    l->__get_data = data;

    // this is so realloc in __get_callback works
    l->__get_response = NULL;
    l->__get_response_size = 1; // for null terminator

    // then put together url
    char url[2048] = "";
    if (l->backend == PURPLE_TOKEN) {
        char payload[512] = "gamekey=";
        strcat(payload, l->gamekey);
        strcat(payload, "&format=csv&limit=5&array=yes&dates=yes");

        char* payload_64 = __base64_encode(payload, strlen(payload));


        char* package = (char*) malloc( sizeof(char) * (strlen(payload_64)+strlen(l->secret)+1) );
        strcpy(package, payload_64);
        strcat(package, l->secret);

        BYTE signature[SHA256_BLOCK_SIZE+1];
        char signature_hex[SHA256_BLOCK_SIZE*2+1];
        sha256_init(l->__sha_ctx);
        sha256_update(l->__sha_ctx, (const unsigned char *) package, strlen(package));
        sha256_final(l->__sha_ctx, signature);
        signature[SHA256_BLOCK_SIZE] = '\0';

        for (int i = 0; i < SHA256_BLOCK_SIZE; i++) {
            // Write 2 hex characters per byte into the char array
            sprintf(signature_hex + (i * 2), "%02x", signature[i]);
        }
        signature_hex[64] = '\0'; // Ensure null termination

        // char url[2048] = "https://purpletoken.com/update/v3/get?payload=";
        strcat(url, "https://purpletoken.com/update/v3/get?payload=");
        strcat(url, payload_64);
        strcat(url, "&sig=");
        strcat(url, signature_hex);

        printf("Requesting: %s\n", url);
    }
    else if (l->backend == DREAMLO) {
        strcat(url, "http://dreamlo.com/lb/");
        strcat(url, l->gamekey);
        strcat(url, "/pipe");

        printf("Requesting: %s\n", url);
    }

    // then put together CURL request and add to multi
    l->__curl_get_scores = curl_easy_init();
    if (!l->__curl_get_scores) {
        printf("error initing curl\n");
    }

    curl_easy_setopt(l->__curl_get_scores, CURLOPT_URL, url);
    curl_easy_setopt(l->__curl_get_scores, CURLOPT_WRITEFUNCTION, __get_callback);
    curl_easy_setopt(l->__curl_get_scores, CURLOPT_WRITEDATA, l);

    curl_multi_add_handle(l->__curl_multi, l->__curl_get_scores);

}

void SubmitLeaderboardScore(Leaderboard* l, char* name, int points, void (*callback)(int, void*), void* data) {

    printf("Multi in submit: %p\n", l->__curl_multi);

    // first assign callback
    l->submit_callback = callback;
    l->__submit_data = data;

    // this is so realloc in __get_callback works
    l->__submit_response = NULL;
    l->__submit_response_size = 0;

    // then put together url
    char url[2048] = "";
    if (l->backend == PURPLE_TOKEN) {
        char payload[512] = "gamekey=";
        strcat(payload, l->gamekey);
        strcat(payload, "&player=");
        strcat(payload, name);
        strcat(payload, "&score=");
        char points_str[12];
        snprintf(points_str, sizeof(points_str), "%d", points);
        strcat(payload, points_str);
        printf("payload: %s\n", payload);

        char* payload_64 = __base64_encode(payload, strlen(payload));


        char* package = (char*) malloc( sizeof(char) * (strlen(payload_64)+strlen(l->secret)+1) );
        strcpy(package, payload_64);
        strcat(package, l->secret);

        BYTE signature[SHA256_BLOCK_SIZE+1];
        char signature_hex[SHA256_BLOCK_SIZE*2+1];
        sha256_init(l->__sha_ctx);
        sha256_update(l->__sha_ctx, (const unsigned char *) package, strlen(package));
        sha256_final(l->__sha_ctx, signature);
        signature[SHA256_BLOCK_SIZE] = '\0';

        for (int i = 0; i < SHA256_BLOCK_SIZE; i++) {
            // Write 2 hex characters per byte into the char array
            sprintf(signature_hex + (i * 2), "%02x", signature[i]);
        }
        signature_hex[64] = '\0'; // Ensure null termination

        // char url[2048] = "https://purpletoken.com/update/v3/submit?payload=";
        strcat(url, "https://purpletoken.com/update/v3/submit?payload=");
        strcat(url, payload_64);
        strcat(url, "&sig=");
        strcat(url, signature_hex);

        printf("Requesting: %s\n", url);
    }
    else if (l->backend == DREAMLO) {
        strcat(url, "http://dreamlo.com/lb/MUEwfMQ9MkqWpHHKLZNaDg5qZS-uX6ek-htFGbTx-G0A/add/");//Carmine/100/0/0");
        strcat(url, name);
        strcat(url, "/");
        char points_str[12];
        snprintf(points_str, sizeof(points_str), "%d", points);
        strcat(url, points_str);
        strcat(url, "/0/0");
        printf("Requesting: %s\n", url);
    }

    // then put together CURL request and add to multi
    l->__curl_submit_score = curl_easy_init();
    if (!l->__curl_submit_score) {
        printf("error initing curl\n");
    }

    curl_easy_setopt(l->__curl_submit_score, CURLOPT_URL, url);
    curl_easy_setopt(l->__curl_submit_score, CURLOPT_WRITEFUNCTION, __submit_callback);
    curl_easy_setopt(l->__curl_submit_score, CURLOPT_WRITEDATA, l);

    curl_multi_add_handle(l->__curl_multi, l->__curl_submit_score);

}