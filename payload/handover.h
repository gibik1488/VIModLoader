#pragma once
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#define HANDOVER_WORD "RELEVO2\n"
#define HANDOVER_ID 8
enum { HANDOVER_HEAR_MS = 300, HANDOVER_BYE_MS = 3000 };
#ifndef HANDOVER_REPLY_MS
#define HANDOVER_REPLY_MS 30000
#endif
struct HandoverAsk { char word[sizeof HANDOVER_WORD - 1], id[HANDOVER_ID]; };
enum HandoverSaid { HANDOVER_YES = 'Y', HANDOVER_GAME = 'G', HANDOVER_SAME = 'S', HANDOVER_NO = 'N', HANDOVER_OLD = 'O' };

static struct HandoverAsk handover_me(const char* id) {
    struct HandoverAsk a = {.id = {0}};
    memcpy(a.word, HANDOVER_WORD, sizeof a.word);
    strncpy(a.id, id, sizeof a.id - 1);
    return a;
}
static void handover_wait(int s, int ms) {
    const struct timeval t = {ms / 1000, ms % 1000 * 1000};
    fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) & ~O_NONBLOCK);
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &t, sizeof t);
}
static int handover_heard(int s, struct HandoverAsk* ask) {
    size_t got = 0;
    handover_wait(s, HANDOVER_HEAR_MS);
    for (ssize_t r; got < sizeof *ask && (r = recv(s, (char*)ask + got, sizeof *ask - got, 0)) > 0;) got += (size_t)r;
    return got == sizeof *ask && !memcmp(ask->word, HANDOVER_WORD, sizeof ask->word);
}
static int handover_there(int s) {
    char c;
    const ssize_t r = recv(s, &c, 1, MSG_PEEK | MSG_DONTWAIT);
    return r > 0 || (r < 0 && (errno == EAGAIN || errno == EWOULDBLOCK));
}
static void handover_reply(int s, enum HandoverSaid what) {
    const char out = (char)what;
    char c;
    send(s, &out, 1, 0);
    handover_wait(s, HANDOVER_BYE_MS);
    while (recv(s, &c, 1, 0) > 0) {}
    close(s);
}
static enum HandoverSaid handover_ask(int port, const char* id) {
    const struct HandoverAsk ask = handover_me(id);
    struct sockaddr_in a = {0};
    char c = HANDOVER_NO;
    const int s = socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0) return HANDOVER_NO;
    a.sin_family = AF_INET;
    a.sin_port = htons((uint16_t)port);
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (!connect(s, (struct sockaddr*)&a, sizeof a)) {
        handover_wait(s, HANDOVER_REPLY_MS);
        const ssize_t sent = send(s, &ask, sizeof ask, 0), r = sent == sizeof ask ? recv(s, &c, 1, 0) : -1;
        if (sent != sizeof ask || !r || (r < 0 && errno != EAGAIN && errno != EWOULDBLOCK)) c = HANDOVER_OLD;
    }
    close(s);
    return (enum HandoverSaid)c;
}
