#include <iostream>
#include <cstring>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <string>

using namespace std;

const char adamKey[] = "adamsocketkey";

void flip_bytes(char *buffer, int length) {
    int keyLength = strlen(adamKey);
    for (int i = 0; i < length; i++) {
        buffer[i] ^= adamKey[i % keyLength];
    }
}

int main(int argc, char *argv[]) {
    int clientSocket = socket(AF_INET, SOCK_STREAM, 0);
    if (clientSocket < 0) {
        return 1;
    }

    sockaddr_in serverAddress;
    memset(&serverAddress, 0, sizeof(serverAddress));
    serverAddress.sin_family = AF_INET;
    serverAddress.sin_port = htons(54000);
    serverAddress.sin_addr.s_addr = inet_addr("127.0.0.1");

    if (connect(clientSocket, (sockaddr *)&serverAddress, sizeof(serverAddress)) < 0) {
        close(clientSocket);
        return 1;
    }

    string adamUser = "Adam";
    string adamPassword = "adampass";
    string actionToSend = "ls";
    if (argc >= 2) {
        adamUser = argv[1];
    }
    if (argc >= 3) {
        adamPassword = argv[2];
    }
    if (argc >= 4) {
        actionToSend = argv[3];
    }

    char userBuffer[256];
    char passBuffer[256];
    memset(userBuffer, 0, sizeof(userBuffer));
    memset(passBuffer, 0, sizeof(passBuffer));

    strncpy(userBuffer, adamUser.c_str(), sizeof(userBuffer) - 1);
    strncpy(passBuffer, adamPassword.c_str(), sizeof(passBuffer) - 1);

    int userSize = strlen(userBuffer);
    int passSize = strlen(passBuffer);

    flip_bytes(userBuffer, userSize);
    flip_bytes(passBuffer, passSize);

    send(clientSocket, userBuffer, userSize, 0);
    send(clientSocket, passBuffer, passSize, 0);

    char loginReply[16];
    memset(loginReply, 0, sizeof(loginReply));
    int replyCount = recv(clientSocket, loginReply, sizeof(loginReply), 0);
    if (replyCount <= 0) {
        close(clientSocket);
        return 1;
    }
    flip_bytes(loginReply, replyCount);
    loginReply[replyCount] = '\0';

    if (string(loginReply) != "OK") {
        close(clientSocket);
        return 0;
    }

    string textToSend = actionToSend;
    char outgoing[1024];
    memset(outgoing, 0, sizeof(outgoing));
    strncpy(outgoing, textToSend.c_str(), sizeof(outgoing) - 1);
    int outSize = strlen(outgoing);
    flip_bytes(outgoing, outSize);
    send(clientSocket, outgoing, outSize, 0);

    char serverAnswer[1024];
    memset(serverAnswer, 0, sizeof(serverAnswer));
    replyCount = recv(clientSocket, serverAnswer, sizeof(serverAnswer), 0);
    if (replyCount <= 0) {
        close(clientSocket);
        return 1;
    }
    flip_bytes(serverAnswer, replyCount);
    serverAnswer[replyCount] = '\0';

    cout << "server replied: " << serverAnswer << endl;

    close(clientSocket);
    return 0;
}
