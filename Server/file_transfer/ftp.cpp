#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdlib.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>

#include "ftp.h"

#define FTP_SERVER_PORT 6770

//SERVER TCP

int main(int argc, char *argv[]) {
    const uint16_t port = argc > 1 ? (uint16_t)atoi(argv[1]) : FTP_SERVER_PORT;
}