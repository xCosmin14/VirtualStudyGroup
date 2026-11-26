#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdlib.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>

#include "chat_aux.h"

#define AUX_CHAT_SERVER_PORT 6769

//SERVER TCP

int main(int argc, char *argv[]) {
    const uint16_t port = argc > 1 ? (uint16_t)atoi(argv[1]) : AUX_CHAT_SERVER_PORT;
}