#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdlib.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>

#include "accounts.h"

#define ACCOUNTS_SERVER_PORT 6767

//SERVER TCP

int main(int argc, char *argv[]) {
    const uint16_t port = argc > 1 ? (uint16_t)atoi(argv[1]) : ACCOUNTS_SERVER_PORT;
}