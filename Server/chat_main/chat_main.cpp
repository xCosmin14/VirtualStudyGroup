#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdlib.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>

#include "chat_main.h"

#define MAIN_CHAT_SERVER_PORT 6768

//SERVER TCP

int main(int argc, char *argv[]) {
    const uint16_t port = argc > 1 ? (uint16_t)atoi(argv[1]) : MAIN_CHAT_SERVER_PORT;
}