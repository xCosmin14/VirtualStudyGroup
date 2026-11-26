#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdlib.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>

#include "udp_utils.h"

#define UDP_SERVER_PORT 6771

//SERVER UDP

int main(int argc, char *argv[]) {
    const uint16_t port = argc > 1 ? (uint16_t)atoi(argv[1]) : UDP_SERVER_PORT;
}