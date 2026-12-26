#include <curl/curl.h>


/****************************** SHA256 ******************************/
#define SHA256_BLOCK_SIZE 32            // SHA256 outputs a 32 byte digest

typedef unsigned char BYTE;             // 8-bit byte
typedef unsigned int  WORD;             // 32-bit word, change to "long" for 16-bit machines

typedef struct {
	BYTE data[64];
	WORD datalen;
	unsigned long long bitlen;
	WORD state[8];
} SHA256_CTX;

/****************************** EZ Leaderboard ******************************/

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

// static size_t __get_callback(void* contents, size_t size, size_t nmemb, void* userp);

// static size_t __submit_callback(void* contents, size_t size, size_t nmemb, void* userp);

// char* __base64_encode(const char *input, size_t len);

/// Initialize your leaderboard.
/// Note: With the Dreamlo backend, gamekey refers to your public code, and secret refers to your private code
Leaderboard LoadLeaderboard(LeaderboardBackend backend, char* gamekey, char* secret);

void UnloadLeaderboard(Leaderboard* l);

void PollLeaderboard(Leaderboard* l);

void GetLeaderboardScores(Leaderboard* l, void (*callback)(LeaderboardEntry*, int, void*), void* data);

void SubmitLeaderboardScore(Leaderboard* l, char* name, int points, void (*callback)(int, void*), void* data);

#ifdef EZ_LEADERBOARD

#include <stdlib.h>
#include <string.h>


/****************************** SHA256 ******************************/
#define ROTLEFT(a,b) (((a) << (b)) | ((a) >> (32-(b))))
#define ROTRIGHT(a,b) (((a) >> (b)) | ((a) << (32-(b))))

#define CH(x,y,z) (((x) & (y)) ^ (~(x) & (z)))
#define MAJ(x,y,z) (((x) & (y)) ^ ((x) & (z)) ^ ((y) & (z)))
#define EP0(x) (ROTRIGHT(x,2) ^ ROTRIGHT(x,13) ^ ROTRIGHT(x,22))
#define EP1(x) (ROTRIGHT(x,6) ^ ROTRIGHT(x,11) ^ ROTRIGHT(x,25))
#define SIG0(x) (ROTRIGHT(x,7) ^ ROTRIGHT(x,18) ^ ((x) >> 3))
#define SIG1(x) (ROTRIGHT(x,17) ^ ROTRIGHT(x,19) ^ ((x) >> 10))

static const WORD k[64] = {
	0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
	0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
	0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
	0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
	0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
	0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
	0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
	0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2
};

void sha256_transform(SHA256_CTX *ctx, const BYTE data[])
{
	WORD a, b, c, d, e, f, g, h, i, j, t1, t2, m[64];

	for (i = 0, j = 0; i < 16; ++i, j += 4)
		m[i] = (data[j] << 24) | (data[j + 1] << 16) | (data[j + 2] << 8) | (data[j + 3]);
	for ( ; i < 64; ++i)
		m[i] = SIG1(m[i - 2]) + m[i - 7] + SIG0(m[i - 15]) + m[i - 16];

	a = ctx->state[0];
	b = ctx->state[1];
	c = ctx->state[2];
	d = ctx->state[3];
	e = ctx->state[4];
	f = ctx->state[5];
	g = ctx->state[6];
	h = ctx->state[7];

	for (i = 0; i < 64; ++i) {
		t1 = h + EP1(e) + CH(e,f,g) + k[i] + m[i];
		t2 = EP0(a) + MAJ(a,b,c);
		h = g;
		g = f;
		f = e;
		e = d + t1;
		d = c;
		c = b;
		b = a;
		a = t1 + t2;
	}

	ctx->state[0] += a;
	ctx->state[1] += b;
	ctx->state[2] += c;
	ctx->state[3] += d;
	ctx->state[4] += e;
	ctx->state[5] += f;
	ctx->state[6] += g;
	ctx->state[7] += h;
}

void sha256_init(SHA256_CTX *ctx)
{
	ctx->datalen = 0;
	ctx->bitlen = 0;
	ctx->state[0] = 0x6a09e667;
	ctx->state[1] = 0xbb67ae85;
	ctx->state[2] = 0x3c6ef372;
	ctx->state[3] = 0xa54ff53a;
	ctx->state[4] = 0x510e527f;
	ctx->state[5] = 0x9b05688c;
	ctx->state[6] = 0x1f83d9ab;
	ctx->state[7] = 0x5be0cd19;
}

void sha256_update(SHA256_CTX *ctx, const BYTE data[], size_t len)
{
	WORD i;

	for (i = 0; i < len; ++i) {
		ctx->data[ctx->datalen] = data[i];
		ctx->datalen++;
		if (ctx->datalen == 64) {
			sha256_transform(ctx, ctx->data);
			ctx->bitlen += 512;
			ctx->datalen = 0;
		}
	}
}

void sha256_final(SHA256_CTX *ctx, BYTE hash[])
{
	WORD i;

	i = ctx->datalen;

	// Pad whatever data is left in the buffer.
	if (ctx->datalen < 56) {
		ctx->data[i++] = 0x80;
		while (i < 56)
			ctx->data[i++] = 0x00;
	}
	else {
		ctx->data[i++] = 0x80;
		while (i < 64)
			ctx->data[i++] = 0x00;
		sha256_transform(ctx, ctx->data);
		memset(ctx->data, 0, 56);
	}

	// Append to the padding the total message's length in bits and transform.
	ctx->bitlen += ctx->datalen * 8;
	ctx->data[63] = ctx->bitlen;
	ctx->data[62] = ctx->bitlen >> 8;
	ctx->data[61] = ctx->bitlen >> 16;
	ctx->data[60] = ctx->bitlen >> 24;
	ctx->data[59] = ctx->bitlen >> 32;
	ctx->data[58] = ctx->bitlen >> 40;
	ctx->data[57] = ctx->bitlen >> 48;
	ctx->data[56] = ctx->bitlen >> 56;
	sha256_transform(ctx, ctx->data);

	// Since this implementation uses little endian byte ordering and SHA uses big endian,
	// reverse all the bytes when copying the final state to the output hash.
	for (i = 0; i < 4; ++i) {
		hash[i]      = (ctx->state[0] >> (24 - i * 8)) & 0x000000ff;
		hash[i + 4]  = (ctx->state[1] >> (24 - i * 8)) & 0x000000ff;
		hash[i + 8]  = (ctx->state[2] >> (24 - i * 8)) & 0x000000ff;
		hash[i + 12] = (ctx->state[3] >> (24 - i * 8)) & 0x000000ff;
		hash[i + 16] = (ctx->state[4] >> (24 - i * 8)) & 0x000000ff;
		hash[i + 20] = (ctx->state[5] >> (24 - i * 8)) & 0x000000ff;
		hash[i + 24] = (ctx->state[6] >> (24 - i * 8)) & 0x000000ff;
		hash[i + 28] = (ctx->state[7] >> (24 - i * 8)) & 0x000000ff;
	}
}

/****************************** EZ Leaderboard Internal ******************************/

static size_t __get_callback(void* contents, size_t size, size_t nmemb, void* userp) {

    size_t packet_size = size * nmemb;

    Leaderboard* l = (Leaderboard*) userp;
    
    char* tmp = realloc(l->__get_response, l->__get_response_size+packet_size);
    if (tmp == NULL) {
        printf("ERROR allocating in callback\n");
        return 0;
    }
    l->__get_response = tmp;
    

    // TODO: if the response begins with <!DOCTYPE html> it's likely that you've sent too many requests too quickly from this IP, and we should report that

    // printf("%s\n", (char*) contents);
    // for (int i = 0; i < nmemb; i++) {
    //     printf("%c", ((char*)contents)[i]);
    // }

    memcpy(l->__get_response+(l->__get_response_size-1), contents, packet_size);

    l->__get_response_size += packet_size;
    l->__get_response[l->__get_response_size] = '\0';

    // for (int i = 0; i < l->__get_response_size; i++) {
    //     printf("%c", l->__get_response[i]);
    // }

    return packet_size;
}

size_t __submit_callback(void* contents, size_t size, size_t nmemb, void* userp) {
    Leaderboard* l = (Leaderboard*) userp;
    size_t packet_size = size * nmemb;

    //unlike the get callback, we can do this here because we know a submit request will only return a single number, i.e. the response will not be split among many packets.

    // for (int i = 0; i < nmemb; i++) {
    //     printf("%c", ((char*)contents)[i]);
    // }
    // printf("\n");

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

/****************************** EZ Leaderboard External ******************************/

Leaderboard LoadLeaderboard(LeaderboardBackend backend, char* gamekey, char* secret) {

    Leaderboard l;

    l.backend = backend;
    l.gamekey = gamekey;
    l.secret = secret;

    curl_global_init(CURL_GLOBAL_DEFAULT);
    l.__curl_multi = curl_multi_init();
    // printf("Multi in load: %p\n", l.__curl_multi);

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

        // printf("\n curl handles \n");
        // printf("get: %p\nsubmit: %p\ndone: %p\n\n", l->__curl_get_scores, l->__curl_submit_score, msg->easy_handle);

        if (msg->msg == CURLMSG_DONE) {
            // printf("response: %s\n", (char*)l->__get_response);
            // printf("l in pollLeaderboard: %p\n", l);
            // for (int i = 0; i < l->__get_response_size; i++) {
            //     printf("%c", ((char*)l->__get_response)[i]);
            // }
            CURL *done_handle = msg->easy_handle;

            CURLcode res = msg->data.result;

            if (res != CURLE_OK) {
                fprintf(stderr, "curl_multi error: %s\n", curl_easy_strerror(res));
            }
            else if (done_handle == l->__curl_get_scores) {
                // printf("get request completed: %p\n", done_handle);
                // printf("response: %s\n", l->__get_response);

                LeaderboardEntry* entries = NULL;
                int score_idx = 0;
                if (l->backend == PURPLE_TOKEN) {

                    const char* deliminator = ",";
                    char* token = strtok(l->__get_response, deliminator);
                    // printf("\ntok: %s\n", token);
                    while (token != NULL) {
                        entries = (LeaderboardEntry*) realloc(entries, sizeof(LeaderboardEntry) * (score_idx+1));

                        strcpy(entries[score_idx].name, token);
                        token = strtok(NULL, deliminator);

                        // if get returns an error, this is our last line of defense
                        if (token == NULL)
                            break;

                        entries[score_idx].points = atoi(token);

                        token = strtok(NULL, deliminator);
                        strcpy(entries[score_idx].date_time, token);

                        score_idx++;

                        token = strtok(NULL, deliminator);
                    }
                }
                else if (l->backend == DREAMLO) {
                    const char* deliminator = "|";
                    char* token = strtok(l->__get_response, deliminator);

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

                        score_idx++;

                        token = strtok(NULL, "\n");
                        token = strtok(NULL, deliminator);
                    }
                }

                l->get_callback(entries, score_idx, (void*) l->__get_data);
                // free(l->__get_response);
                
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

    // printf("Multi in get: %p\n", l->__curl_multi);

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

    // printf("Multi in submit: %p\n", l->__curl_multi);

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
        // printf("payload: %s\n", payload);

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

        strcat(url, "https://purpletoken.com/update/v3/submit?payload=");
        strcat(url, payload_64);
        strcat(url, "&sig=");
        strcat(url, signature_hex);

        // printf("Requesting: %s\n", url);
    }
    else if (l->backend == DREAMLO) {
        strcat(url, "http://dreamlo.com/lb/");
        strcat(url, l->secret);
        strcat(url, "/add/");//Carmine/100/0/0");
        strcat(url, name);
        strcat(url, "/");
        char points_str[12];
        snprintf(points_str, sizeof(points_str), "%d", points);
        strcat(url, points_str);
        strcat(url, "/0/0");
        // printf("Requesting: %s\n", url);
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
#endif // EZ_LEADERBOARD